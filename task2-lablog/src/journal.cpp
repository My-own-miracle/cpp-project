#include "journal.hpp"

#include "crc32.hpp"

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <span>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace lablog::detail {
namespace {

constexpr std::array<std::uint8_t, 4> kMagic{'L', 'A', 'B', 'L'};
constexpr std::uint32_t kVersion = 1;

void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFFU));
}

std::uint32_t get_u32(const std::uint8_t* bytes) {
    return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8) |
           (static_cast<std::uint32_t>(bytes[2]) << 16) |
           (static_cast<std::uint32_t>(bytes[3]) << 24);
}

void check_header_bytes(const std::uint8_t* header) {
    for (std::size_t i = 0; i < kMagic.size(); ++i) {
        if (header[i] != kMagic[i]) {
            throw corrupt_error(0, "bad journal magic");
        }
    }
    const std::uint32_t version = get_u32(header + 4);
    if (version != kVersion) {
        throw unknown_version(version, 4);
    }
}

std::array<std::uint8_t, kHeaderSize> make_header() {
    std::array<std::uint8_t, kHeaderSize> header{};
    header[0] = kMagic[0];
    header[1] = kMagic[1];
    header[2] = kMagic[2];
    header[3] = kMagic[3];
    header[4] = 1; // версия u32 = 1, LE
    return header;
}
void pwrite_all(int fd, const std::uint8_t* data, std::size_t size, std::size_t offset) {
    std::size_t done = 0;
    while (done < size) {
        const ssize_t written =
            ::pwrite(fd, data + done, size - done, static_cast<off_t>(offset + done));
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw io_error(errno, "pwrite journal");
        }
        if (written == 0) {
            throw io_error(EIO, "pwrite journal: zero write");
        }
        done += static_cast<std::size_t>(written);
    }
}

bool pread_all(int fd, std::uint8_t* data, std::size_t size, std::size_t offset) {
    std::size_t done = 0;
    while (done < size) {
        const ssize_t got =
            ::pread(fd, data + done, size - done, static_cast<off_t>(offset + done));
        if (got < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw io_error(errno, "pread journal");
        }
        if (got == 0) {
            return false;
        }
        done += static_cast<std::size_t>(got);
    }
    return true;
}

bool read_u32(const std::vector<std::uint8_t>& payload, std::size_t& index, std::uint32_t& value) {
    if (index + 4 > payload.size()) {
        return false;
    }
    value = get_u32(payload.data() + index);
    index += 4;
    return true;
}

bool read_string(const std::vector<std::uint8_t>& payload, std::size_t& index, std::string& out) {
    std::uint32_t length = 0;
    if (!read_u32(payload, index, length)) {
        return false;
    }
    const auto size = static_cast<std::size_t>(length);
    if (size > payload.size() - index) {
        return false;
    }
    out.assign(reinterpret_cast<const char*>(payload.data() + index), size);
    index += size;
    return true;
}

bool decode_payload(const std::vector<std::uint8_t>& payload, journal_entry& out) {
    if (payload.empty()) {
        return false;
    }
    const auto op = static_cast<op_code>(payload[0]);
    std::size_t index = 1;
    if (op == op_code::record) {
        std::string label;
        std::string value;
        if (!read_string(payload, index, label) || !read_string(payload, index, value)) {
            return false;
        }
        if (index != payload.size()) {
            return false;
        }
        out.op = op_code::record;
        out.label = std::move(label);
        out.value = std::move(value);
        return true;
    }
    if (op == op_code::erase) {
        std::string label;
        if (!read_string(payload, index, label)) {
            return false;
        }
        if (index != payload.size()) {
            return false;
        }
        out.op = op_code::erase;
        out.label = std::move(label);
        out.value = std::nullopt;
        return true;
    }
    return false;
}

} // namespace

std::vector<std::uint8_t> encode_record_payload(const std::string& label,
                                                const std::string& value) {
    std::vector<std::uint8_t> payload;
    payload.push_back(static_cast<std::uint8_t>(op_code::record));
    put_u32(payload, static_cast<std::uint32_t>(label.size()));
    payload.insert(payload.end(), label.begin(), label.end());
    put_u32(payload, static_cast<std::uint32_t>(value.size()));
    payload.insert(payload.end(), value.begin(), value.end());
    return payload;
}

std::vector<std::uint8_t> encode_erase_payload(const std::string& label) {
    std::vector<std::uint8_t> payload;
    payload.push_back(static_cast<std::uint8_t>(op_code::erase));
    put_u32(payload, static_cast<std::uint32_t>(label.size()));
    payload.insert(payload.end(), label.begin(), label.end());
    return payload;
}

std::vector<std::uint8_t> encode_frame(const std::vector<std::uint8_t>& payload) {
    std::vector<std::uint8_t> frame;
    frame.reserve(4 + payload.size() + 4);
    put_u32(frame, static_cast<std::uint32_t>(payload.size()));
    frame.insert(frame.end(), payload.begin(), payload.end());
    const std::uint32_t checksum =
        crc32(std::span<const std::uint8_t>(payload.data(), payload.size()));
    put_u32(frame, checksum);
    return frame;
}

journal_file::journal_file(const std::filesystem::path& path) : path_(path) {
    fd_ = ::open(path_.c_str(), O_RDWR | O_CREAT, static_cast<mode_t>(0644));
    if (fd_ < 0) {
        throw io_error(errno, "open " + path_.string());
    }
    try {
        struct stat info{};
        if (::fstat(fd_, &info) != 0) {
            throw io_error(errno, "fstat " + path_.string());
        }
        size_ = static_cast<std::size_t>(info.st_size);
        if (size_ == 0) {
            initialize_header();
            return;
        }
        if (size_ < kHeaderSize) {
            throw corrupt_error(0, "journal header truncated");
        }
        std::array<std::uint8_t, kHeaderSize> header{};
        if (!pread_all(fd_, header.data(), header.size(), 0)) {
            throw corrupt_error(0, "journal header unreadable");
        }
        check_header_bytes(header.data());
        recover();
    } catch (...) {
        ::close(fd_);
        fd_ = -1;
        throw;
    }
}

journal_file::~journal_file() {
    if (fd_ >= 0) {
        ::close(fd_);
    }
}

void journal_file::initialize_header() {
    const auto header = encode_header();
    pwrite_all(fd_, header.data(), header.size(), 0);
    size_ = kHeaderSize;
    entries_.clear();
}

void journal_file::recover() {
    std::size_t offset = kHeaderSize;
    while (offset < size_) {
        if (size_ - offset < 4) {
            break; // обрыв в хвосте: не хватает длины
        }
        std::uint8_t length_bytes[4];
        if (!pread_all(fd_, length_bytes, sizeof(length_bytes), offset)) {
            break;
        }
        const std::uint32_t length = get_u32(length_bytes);
        const std::size_t after_length = size_ - offset - 4;
        if (length == 0 || after_length < 4) {
            break;
        }
        const auto payload_size = static_cast<std::size_t>(length);
        if (payload_size > after_length - 4) {
            break; // обрыв: не хватает payload/CRC
        }

        std::vector<std::uint8_t> payload(payload_size);
        if (payload_size > 0 && !pread_all(fd_, payload.data(), payload_size, offset + 4)) {
            break;
        }
        std::uint8_t crc_bytes[4];
        if (!pread_all(fd_, crc_bytes, sizeof(crc_bytes), offset + 4 + payload_size)) {
            break;
        }
        const std::uint32_t stored = get_u32(crc_bytes);
        if (crc32(std::span<const std::uint8_t>(payload.data(), payload.size())) != stored) {
            break; // битая запись: отбрасываем её и всё после
        }

        journal_entry entry;
        if (!decode_payload(payload, entry)) {
            throw corrupt_error(offset, "malformed journal payload");
        }
        entries_.push_back(std::move(entry));
        offset += 4 + payload_size + 4;
    }

    // Хвост (обрезанная/битая запись) отрезаем, чтобы последующие append были чистыми.
    if (offset < size_) {
        if (::ftruncate(fd_, static_cast<off_t>(offset)) != 0) {
            throw io_error(errno, "ftruncate journal tail");
        }
        size_ = offset;
        if (::fsync(fd_) != 0) {
            throw io_error(errno, "fsync journal tail");
        }
    }
}

void journal_file::append_payload(const std::vector<std::uint8_t>& payload) {
    const std::vector<std::uint8_t> frame = encode_frame(payload);
    const std::size_t old_size = size_;
    const bool fault_enabled = fault_write_bytes_ != 0;
    bool durable_fault = false;
    try {
        if (!fault_enabled) {
            pwrite_all(fd_, frame.data(), frame.size(), old_size);
        } else {
            const bool full = fault_write_bytes_ >= frame.size();
            const std::size_t to_write = full ? frame.size() : fault_write_bytes_;
            pwrite_all(fd_, frame.data(), to_write, old_size);
            if (!full) {
                throw io_error(EIO, "injected fault: partial journal write");
            }
            if (fault_after_fsync_) {
                if (::fsync(fd_) != 0) {
                    throw io_error(errno, "fsync after injected write");
                }
                size_ = old_size + frame.size();
                durable_fault = true;
                throw io_error(EIO, "injected fault: after fsync");
            }
            throw io_error(EIO, "injected fault: before fsync");
        }
    } catch (...) {
        fault_write_bytes_ = 0;
        fault_after_fsync_ = false;
        if (!durable_fault) {
            ::ftruncate(fd_, static_cast<off_t>(old_size));
            size_ = old_size;
        }
        throw;
    }
    size_ = old_size + frame.size();
    fault_write_bytes_ = 0;
    fault_after_fsync_ = false;
}

void journal_file::append_record(const std::string& label, const std::string& value) {
    const std::vector<std::uint8_t> payload = encode_record_payload(label, value);
    append_payload(payload);
    if (cache_entries_) {
        entries_.push_back(journal_entry{op_code::record, label, value});
    }
}

void journal_file::append_erase(const std::string& label) {
    const std::vector<std::uint8_t> payload = encode_erase_payload(label);
    append_payload(payload);
    if (cache_entries_) {
        entries_.push_back(journal_entry{op_code::erase, label, std::nullopt});
    }
}

void journal_file::disable_entries_cache() {
    cache_entries_ = false;
    entries_.clear();
    entries_.shrink_to_fit();
}

void journal_file::set_fault_injection(std::size_t write_limit, bool after_fsync) {
    fault_write_bytes_ = write_limit;
    fault_after_fsync_ = after_fsync;
}

void journal_file::fsync_now() {
    if (::fsync(fd_) != 0) {
        throw io_error(errno, "fsync journal");
    }
}

void journal_file::reset_to_header() {
    if (::ftruncate(fd_, static_cast<off_t>(kHeaderSize)) != 0) {
        throw io_error(errno, "ftruncate journal");
    }
    size_ = kHeaderSize;
    entries_.clear();
    fsync_now();
}

std::array<std::uint8_t, kHeaderSize> encode_header() {
    return make_header();
}

std::vector<journal_entry> read_records_file(const std::filesystem::path& path) {
    const int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) {
        throw io_error(errno, "open " + path.string());
    }

    std::vector<std::uint8_t> file;
    try {
        struct stat info{};
        if (::fstat(fd, &info) != 0) {
            throw io_error(errno, "fstat " + path.string());
        }
        const auto size = static_cast<std::size_t>(info.st_size);
        if (size < kHeaderSize) {
            throw corrupt_error(0, "file header truncated");
        }
        file.resize(size);
        if (!pread_all(fd, file.data(), size, 0)) {
            throw corrupt_error(0, "file unreadable");
        }
    } catch (...) {
        ::close(fd);
        throw;
    }
    ::close(fd);

    check_header_bytes(file.data());

    std::vector<journal_entry> entries;
    std::size_t offset = kHeaderSize;
    while (offset < file.size()) {
        if (file.size() - offset < 4) {
            throw corrupt_error(offset, "truncated record length");
        }
        const std::uint32_t length = get_u32(file.data() + offset);
        const std::size_t after_length = file.size() - offset - 4;
        if (length == 0 || after_length < 4) {
            throw corrupt_error(offset, "bad record length");
        }
        const auto payload_size = static_cast<std::size_t>(length);
        if (payload_size > after_length - 4) {
            throw corrupt_error(offset, "truncated record payload");
        }
        const std::uint8_t* payload_begin = file.data() + offset + 4;
        const std::vector<std::uint8_t> payload(payload_begin, payload_begin + payload_size);
        const std::uint32_t stored = get_u32(payload_begin + payload_size);
        if (crc32(std::span<const std::uint8_t>(payload.data(), payload.size())) != stored) {
            throw corrupt_error(offset, "record CRC mismatch");
        }
        journal_entry entry;
        if (!decode_payload(payload, entry)) {
            throw corrupt_error(offset, "malformed record");
        }
        entries.push_back(std::move(entry));
        offset += 4 + payload_size + 4;
    }
    return entries;
}

} // namespace lablog::detail
