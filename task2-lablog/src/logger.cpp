#include "lablog/logger.hpp"

#include "journal.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fcntl.h>
#include <filesystem>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

namespace lablog {
namespace {

// F = 1: отложенный групповой fsync, N = 4 + (V mod 4) = 6 для V = 10.
constexpr std::size_t kSyncBatch = 6;
// T = 1: уплотнение при >= 128 операциях внутри мутаций.
constexpr std::size_t kCompactOps = 128;

void write_all(int fd, const std::uint8_t* data, std::size_t size) {
    std::size_t done = 0;
    while (done < size) {
        const ssize_t written = ::write(fd, data + done, size - done);
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw io_error(errno, "write summary");
        }
        if (written == 0) {
            throw io_error(EIO, "write summary: zero write");
        }
        done += static_cast<std::size_t>(written);
    }
}

// Атомарная запись сводки: temp -> fsync -> rename -> fsync каталога.
void write_summary_atomic(const std::filesystem::path& dir,
                          const std::vector<std::uint8_t>& bytes) {
    const auto final_path = dir / "summary.bin";
    const auto temp_path = dir / "summary.bin.tmp";

    int fd = ::open(temp_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, static_cast<mode_t>(0644));
    if (fd < 0) {
        throw io_error(errno, "open " + temp_path.string());
    }
    try {
        write_all(fd, bytes.data(), bytes.size());
        if (::fsync(fd) != 0) {
            throw io_error(errno, "fsync " + temp_path.string());
        }
        if (::close(fd) != 0) {
            fd = -1;
            throw io_error(errno, "close " + temp_path.string());
        }
        fd = -1;
    } catch (...) {
        if (fd >= 0) {
            ::close(fd);
        }
        ::unlink(temp_path.c_str());
        throw;
    }

    if (::rename(temp_path.c_str(), final_path.c_str()) != 0) {
        const int code = errno;
        ::unlink(temp_path.c_str());
        throw io_error(code, "rename " + final_path.string());
    }

    const int dir_fd = ::open(dir.c_str(), O_RDONLY | O_DIRECTORY);
    if (dir_fd < 0) {
        throw io_error(errno, "open directory " + dir.string());
    }
    if (::fsync(dir_fd) != 0) {
        const int code = errno;
        ::close(dir_fd);
        throw io_error(code, "fsync directory " + dir.string());
    }
    ::close(dir_fd);
}

} // namespace

struct logger::impl {
    struct entry {
        std::optional<value_t> value; // nullopt — значение вытеснено из ОЗУ
        std::list<label_t>::iterator fifo_pos{};
        bool in_fifo = false;
    };

    impl(const std::filesystem::path& dir, config cfg)
        : cfg_(cfg), dir_(dir), journal_(prepare_directory(dir)) {
        load_summary();
        for (const auto& item : journal_.entries()) {
            apply(item);
        }
        // Дальше записи журнала не держим в ОЗУ — читаем с диска по требованию.
        journal_.disable_entries_cache();
        enforce_limit();
        journal_.set_fault_injection(cfg_.fault_write_bytes, cfg_.fault_after_fsync);
    }

    ~impl() {
        // F = 1: обязательно flush в деструкторе.
        try {
            journal_.fsync_now();
        } catch (...) {
            // деструктор не бросает
        }
    }

    static std::filesystem::path prepare_directory(const std::filesystem::path& dir) {
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        if (ec) {
            throw io_error(ec.value(), "create directory " + dir.string());
        }
        return dir / "journal.bin";
    }

    void load_summary() {
        const auto path = dir_ / "summary.bin";
        std::error_code ec;
        const bool present = std::filesystem::exists(path, ec);
        if (ec) {
            throw io_error(ec.value(), "stat " + path.string());
        }
        if (!present) {
            return;
        }
        for (const auto& item : detail::read_records_file(path)) {
            apply(item);
        }
    }

    void apply(const detail::journal_entry& item) {
        if (item.op == detail::op_code::record) {
            if (item.value.has_value()) {
                apply_record(item.label, *item.value);
            }
        } else {
            apply_erase(item.label);
        }
    }

    void apply_record(label_t label, value_t value) {
        const auto it = data_.find(label);
        if (it != data_.end()) {
            if (it->second.value.has_value()) {
                ram_used_ -= it->first.size() + it->second.value->size();
            }
            it->second.value = std::move(value);
            ram_used_ += it->first.size() + it->second.value->size();
            if (!it->second.in_fifo) {
                fifo_.push_back(it->first);
                it->second.fifo_pos = std::prev(fifo_.end());
                it->second.in_fifo = true;
            }
            return;
        }
        auto [pos, inserted] = data_.emplace(std::move(label), entry{});
        (void)inserted;
        pos->second.value = std::move(value);
        ram_used_ += pos->first.size() + pos->second.value->size();
        fifo_.push_back(pos->first);
        pos->second.fifo_pos = std::prev(fifo_.end());
        pos->second.in_fifo = true;
    }

    void apply_erase(const label_t& label) {
        const auto it = data_.find(label);
        if (it == data_.end()) {
            return;
        }
        if (it->second.in_fifo) {
            fifo_.erase(it->second.fifo_pos);
            it->second.in_fifo = false;
        }
        if (it->second.value.has_value()) {
            ram_used_ -= it->first.size() + it->second.value->size();
        }
        data_.erase(it);
    }

    // FIFO: вытесняем самые старые по вставке, пока не влезаем в ram_limit.
    void enforce_limit() {
        while (ram_used_ > cfg_.ram_limit && !fifo_.empty()) {
            label_t oldest = std::move(fifo_.front());
            fifo_.pop_front();
            const auto it = data_.find(oldest);
            if (it == data_.end() || !it->second.value.has_value()) {
                continue;
            }
            ram_used_ -= it->first.size() + it->second.value->size();
            it->second.value = std::nullopt;
            it->second.in_fifo = false;
        }
    }

    std::optional<value_t> value_of(const label_t& label) const {
        const auto it = data_.find(label);
        if (it == data_.end()) {
            return std::nullopt;
        }
        if (it->second.value.has_value()) {
            return it->second.value;
        }
        return load_from_disk(label);
    }

    bool is_resident(const label_t& label) const {
        const auto it = data_.find(label);
        return it != data_.end() && it->second.value.has_value();
    }

    void scan_file_for(const std::filesystem::path& path, const label_t& label,
                       std::optional<value_t>& result) const {
        std::error_code ec;
        const bool present = std::filesystem::exists(path, ec);
        if (ec) {
            throw io_error(ec.value(), "stat " + path.string());
        }
        if (!present) {
            return;
        }
        for (const auto& item : detail::read_records_file(path)) {
            if (item.label != label) {
                continue;
            }
            if (item.op == detail::op_code::record) {
                result = item.value;
            } else {
                result = std::nullopt;
            }
        }
    }

    // C7: значение вытесненной метки читается с диска (сводка, затем журнал).
    std::optional<value_t> load_from_disk(const label_t& label) const {
        std::optional<value_t> result;
        scan_file_for(dir_ / "summary.bin", label, result);
        scan_file_for(dir_ / "journal.bin", label, result);
        return result;
    }

    std::vector<std::uint8_t> summary_bytes() const {
        std::vector<std::uint8_t> bytes;
        const auto header = detail::encode_header();
        bytes.insert(bytes.end(), header.begin(), header.end());
        // std::map обходит ключи в отсортированном порядке.
        for (const auto& [label, record] : data_) {
            std::optional<value_t> value = record.value;
            if (!value.has_value()) {
                value = load_from_disk(label);
            }
            if (!value.has_value()) {
                continue;
            }
            const auto payload = detail::encode_record_payload(label, *value);
            const auto frame = detail::encode_frame(payload);
            bytes.insert(bytes.end(), frame.begin(), frame.end());
        }
        return bytes;
    }

    void write_summary_and_reset() {
        write_summary_atomic(dir_, summary_bytes());
        journal_.reset_to_header();
        pending_sync_ = 0;
        ops_since_compact_ = 0;
    }

    void after_mutation() {
        ++pending_sync_;
        if (pending_sync_ >= kSyncBatch) {
            journal_.fsync_now();
            pending_sync_ = 0;
        }
        ++ops_since_compact_;
        if (ops_since_compact_ >= kCompactOps) {
            write_summary_and_reset();
        }
    }

    config cfg_;
    std::filesystem::path dir_;
    detail::journal_file journal_;
    std::map<label_t, entry> data_;
    std::list<label_t> fifo_;
    std::size_t ram_used_ = 0;
    std::size_t pending_sync_ = 0;
    std::size_t ops_since_compact_ = 0;
};
logger::logger(std::filesystem::path dir, config cfg) : impl_(std::make_unique<impl>(dir, cfg)) {}

logger::~logger() = default;

logger::iterator::iterator(const logger* owner, std::shared_ptr<const std::vector<label_t>> keys,
                           std::size_t position)
    : owner_(owner), keys_(std::move(keys)), position_(position) {}

bool logger::iterator::at_end() const {
    return !keys_ || position_ >= keys_->size();
}

record_view logger::iterator::operator*() const {
    const label_t& key = (*keys_)[position_];
    return record_view{key, owner_->read(key)};
}

logger::iterator& logger::iterator::operator++() {
    ++position_;
    return *this;
}

logger::iterator logger::iterator::operator++(int) {
    iterator copy = *this;
    ++(*this);
    return copy;
}

bool logger::iterator::operator==(const iterator& other) const {
    if (at_end() && other.at_end()) {
        return true;
    }
    return keys_ == other.keys_ && position_ == other.position_;
}

bool logger::iterator::operator!=(const iterator& other) const {
    return !(*this == other);
}

logger::iterator logger::begin() const {
    auto keys = std::make_shared<std::vector<label_t>>();
    keys->reserve(impl_->data_.size());
    for (const auto& item : impl_->data_) {
        keys->push_back(item.first);
    }
    return iterator(this, std::move(keys), 0);
}

logger::iterator logger::end() const {
    return iterator(this, nullptr, 0);
}

std::pair<logger::iterator, logger::iterator> logger::range(const label_t& from,
                                                            const label_t& to) const {
    auto keys = std::make_shared<std::vector<label_t>>();
    for (auto it = impl_->data_.lower_bound(from); it != impl_->data_.end() && it->first < to;
         ++it) {
        keys->push_back(it->first);
    }
    return {iterator(this, keys, 0), iterator(this, keys, keys->size())};
}

std::optional<value_t> logger::record(label_t label, value_t value) {
    std::optional<value_t> previous = impl_->value_of(label);

    // C1: сначала журнал (может бросить io_error — тогда память не меняется).
    impl_->journal_.append_record(label, value);

    impl_->apply_record(std::move(label), std::move(value));
    impl_->enforce_limit();
    impl_->after_mutation();
    return previous;
}

std::optional<value_t> logger::read(const label_t& label) const {
    return impl_->value_of(label);
}

std::optional<value_t> logger::erase(const label_t& label) {
    if (impl_->data_.find(label) == impl_->data_.end()) {
        return std::nullopt; // стёртой/отсутствующей метки нет — состояние не меняется
    }
    std::optional<value_t> previous = impl_->value_of(label);

    // C2: tombstone в журнал, затем удаление из памяти.
    impl_->journal_.append_erase(label);
    impl_->apply_erase(label);
    impl_->after_mutation();
    return previous;
}

std::size_t logger::size() const noexcept {
    return impl_->data_.size();
}

std::size_t logger::journal_size() const {
    return impl_->journal_.size();
}

bool logger::is_resident(const label_t& label) const {
    return impl_->is_resident(label);
}

void logger::summary() {
    impl_->write_summary_and_reset();
}

void logger::compact() {
    impl_->write_summary_and_reset();
}

} // namespace lablog
