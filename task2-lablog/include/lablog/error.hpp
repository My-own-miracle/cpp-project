#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <system_error>

namespace lablog {

// Базовый класс всех ошибок библиотеки (C8).
class error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Диск/файл недоступен. Несёт код ОС (errno).
class io_error : public error {
public:
    io_error(int code, const std::string& what)
        : error(what + ": " + std::error_code(code, std::generic_category()).message()),
          code_(code) {}

    int code() const noexcept {
        return code_;
    }

private:
    int code_;
};

// Данные повреждены. Несёт смещение проблемного места.
class corrupt_error : public error {
public:
    corrupt_error(std::size_t offset, const std::string& what)
        : error(what + " (offset " + std::to_string(offset) + ")"), offset_(offset) {}

    std::size_t offset() const noexcept {
        return offset_;
    }

private:
    std::size_t offset_;
};

// Неизвестная версия формата — частный случай повреждения.
class unknown_version : public corrupt_error {
public:
    unknown_version(std::uint32_t version, std::size_t offset)
        : corrupt_error(offset, "unknown journal version " + std::to_string(version)),
          version_(version) {}

    std::uint32_t version() const noexcept {
        return version_;
    }

private:
    std::uint32_t version_;
};

} // namespace lablog
