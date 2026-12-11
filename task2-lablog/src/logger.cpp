#include "lablog/logger.hpp"

#include "journal.hpp"

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

namespace lablog {
namespace {

// F = 1: отложенный групповой fsync, N = 4 + (V mod 4) = 6 для V = 10.
constexpr std::size_t kSyncBatch = 6;

} // namespace

struct logger::impl {
    struct entry {
        std::optional<value_t> value; // nullopt — значение вытеснено из ОЗУ (позже)
    };

    impl(const std::filesystem::path& dir, config cfg)
        : cfg_(cfg), journal_(prepare_directory(dir)) {
        for (const auto& item : journal_.entries()) {
            apply(item);
        }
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

    void apply(const detail::journal_entry& item) {
        if (item.op == detail::op_code::record) {
            data_[item.label] = entry{item.value};
        } else {
            data_.erase(item.label);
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

    // Заглушка до реализации вытеснения: будет читать значение с диска.
    std::optional<value_t> load_from_disk(const label_t& /*label*/) const {
        return std::nullopt;
    }

    void after_mutation() {
        ++pending_sync_;
        if (pending_sync_ >= kSyncBatch) {
            journal_.fsync_now();
            pending_sync_ = 0;
        }
        ++ops_since_compact_;
    }

    config cfg_;
    detail::journal_file journal_;
    std::map<label_t, entry> data_;
    std::size_t pending_sync_ = 0;
    std::size_t ops_since_compact_ = 0;
};

logger::logger(std::filesystem::path dir, config cfg) : impl_(std::make_unique<impl>(dir, cfg)) {}

logger::~logger() = default;

std::optional<value_t> logger::record(label_t label, value_t value) {
    std::optional<value_t> previous = impl_->value_of(label);

    // C1: сначала журнал (может бросить io_error — тогда память не меняется).
    impl_->journal_.append_record(label, value);

    const auto it = impl_->data_.find(label);
    if (it != impl_->data_.end()) {
        it->second.value = std::move(value);
    } else {
        impl_->data_.emplace(std::move(label), impl::entry{std::move(value)});
    }
    impl_->after_mutation();
    return previous;
}

std::optional<value_t> logger::read(const label_t& label) const {
    return impl_->value_of(label);
}

std::optional<value_t> logger::erase(const label_t& label) {
    const auto it = impl_->data_.find(label);
    if (it == impl_->data_.end()) {
        return std::nullopt; // стёртой/отсутствующей метки нет — состояние не меняется
    }
    std::optional<value_t> previous = impl_->value_of(label);

    // C2: tombstone в журнал, затем удаление из памяти.
    impl_->journal_.append_erase(label);
    impl_->data_.erase(label);
    impl_->after_mutation();
    return previous;
}

std::size_t logger::size() const noexcept {
    return impl_->data_.size();
}

std::size_t logger::journal_size() const {
    return impl_->journal_.size();
}

} // namespace lablog
