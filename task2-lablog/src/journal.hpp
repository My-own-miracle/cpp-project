#pragma once

#include "lablog/error.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace lablog::detail {

constexpr std::size_t kHeaderSize = 16;

enum class op_code : std::uint8_t { record = 0x01, erase = 0x02 };

struct journal_entry {
    op_code op = op_code::record;
    std::string label;
    std::optional<std::string> value;
};

// Заголовок файла журнала/сводки: LABL + u32 version=1 + 8 нулевых байт.
std::array<std::uint8_t, kHeaderSize> encode_header();

// payload-кодирование (K = 0: строка/строка)
std::vector<std::uint8_t> encode_record_payload(const std::string& label, const std::string& value);
std::vector<std::uint8_t> encode_erase_payload(const std::string& label);

// R = 1: [u32 length][payload][u32 CRC(payload)]
std::vector<std::uint8_t> encode_frame(const std::vector<std::uint8_t>& payload);

// Строгое чтение файла записей (журнал/сводка) без обрыва хвоста:
// любое повреждение -> corrupt_error/unknown_version.
std::vector<journal_entry> read_records_file(const std::filesystem::path& path);

// Файл журнала: заголовок LABL/v1, append записей, восстановление с обрывом хвоста.
class journal_file {
public:
    explicit journal_file(const std::filesystem::path& path);
    ~journal_file();

    journal_file(const journal_file&) = delete;
    journal_file& operator=(const journal_file&) = delete;

    void append_record(const std::string& label, const std::string& value);
    void append_erase(const std::string& label);
    void append_payload(const std::vector<std::uint8_t>& payload);

    void fsync_now();
    void reset_to_header();

    // Отключает удержание разобранных записей в ОЗУ (нужно для вытеснения):
    // после этого append не копит entries_, а чтение идёт с диска.
    void disable_entries_cache();

    // Тестовая инъекция отказа (одноразовая): записать не более write_limit
    // байт очередной записи и бросить io_error. after_fsync=true — запись
    // полная и fsync выполнен (имитация «запись успела на диск»).
    void set_fault_injection(std::size_t write_limit, bool after_fsync);

    std::size_t size() const noexcept {
        return size_;
    }
    const std::vector<journal_entry>& entries() const noexcept {
        return entries_;
    }

private:
    void initialize_header();
    void recover();

    int fd_ = -1;
    std::filesystem::path path_;
    std::size_t size_ = 0;
    std::vector<journal_entry> entries_;
    bool cache_entries_ = true;
    std::size_t fault_write_bytes_ = 0;
    bool fault_after_fsync_ = false;
};

} // namespace lablog::detail
