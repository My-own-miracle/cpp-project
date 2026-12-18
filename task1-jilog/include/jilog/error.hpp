#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>

namespace jilog {

// Координата проблемного места: строка и столбец, 1-based,
// столбец считается в кодовых точках.
struct position {
    std::size_t line = 1;
    std::size_t column = 1;
};

inline std::string format_diagnostic(const position& pos, std::string_view reason) {
    std::string message = "ЖИ-1: строка ";
    message += std::to_string(pos.line);
    message += ", столбец ";
    message += std::to_string(pos.column);
    message += ": ";
    message += reason;
    return message;
}

// Базовый класс всех ошибок библиотеки.
class error : public std::runtime_error {
public:
    explicit error(const std::string& what) : std::runtime_error(what) {}
    explicit error(const char* what) : std::runtime_error(what) {}
};

// Дефект текста ЖИ-1: всегда несёт координату.
class syntax_error : public error {
public:
    syntax_error(const position& pos, const std::string& reason)
        : error(format_diagnostic(pos, reason)), pos_(pos) {}

    const position& where() const noexcept {
        return pos_;
    }

private:
    position pos_;
};

// Нарушение контракта доступа к узлу (неверный тип/вид).
class type_error : public error {
public:
    using error::error;
};

} // namespace jilog
