#include <doctest.h>

#include "jilog/error.hpp"

#include <cstddef>
#include <functional>
#include <string>

// Общий тестовый помощник. Реализация вынесена в .cpp, чтобы в каталоге
// tests/ не было заголовочных файлов (требование ревью).
void expect_syntax_at(const std::function<void()>& fn, std::size_t line, std::size_t column) {
    try {
        fn();
        FAIL("ожидалось syntax_error, но разбор завершился успешно");
    } catch (const jilog::syntax_error& error) {
        CHECK(error.where().line == line);
        CHECK(error.where().column == column);
        const std::string message = error.what();
        const std::string prefix =
            "ЖИ-1: строка " + std::to_string(line) + ", столбец " + std::to_string(column) + ":";
        CHECK(message.rfind(prefix, 0) == 0);
        CHECK((message.find("ожидался") != std::string::npos ||
               message.find("недопустим") != std::string::npos));
    }
}
