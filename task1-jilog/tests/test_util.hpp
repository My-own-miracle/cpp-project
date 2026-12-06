#pragma once

#include <doctest.h>

#include "jilog/error.hpp"

#include <cstddef>
#include <string>

namespace testutil {

inline std::string diagnostic_prefix(std::size_t line, std::size_t column) {
    return "ЖИ-1: строка " + std::to_string(line) + ", столбец " + std::to_string(column) + ":";
}

// Проверяет, что fn бросает syntax_error ровно в координате (line, column),
// с шаблонным префиксом и словом-маркером причины.
template <typename Fn> void expect_syntax_at(Fn&& fn, std::size_t line, std::size_t column) {
    try {
        fn();
        FAIL("ожидалось syntax_error, но разбор завершился успешно");
    } catch (const jilog::syntax_error& error) {
        CHECK(error.where().line == line);
        CHECK(error.where().column == column);
        const std::string message = error.what();
        const std::string prefix = diagnostic_prefix(line, column);
        CHECK(message.rfind(prefix, 0) == 0);
        CHECK((message.find("ожидался") != std::string::npos ||
               message.find("недопустим") != std::string::npos));
    }
}

} // namespace testutil
