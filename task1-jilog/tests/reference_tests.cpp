#include <doctest.h>

#include "test_util.hpp"

#include "jilog/reader.hpp"
#include "jilog/writer.hpp"

#include <string>
#include <vector>

using jilog::reader;
using jilog::writer;
using testutil::expect_syntax_at;

namespace {

struct output_case {
    std::string input;
    std::string expected;
};

struct error_case {
    std::string input;
    std::size_t line;
    std::size_t column;
};

std::string compact(const std::string& text) {
    return writer{}.dump(reader{}.parse(text));
}

} // namespace

// Эталонная таблица «вход -> компактные байты вывода» (§6.2).
TEST_CASE("reference: вход -> байты вывода (>= 20 случаев)") {
    const std::vector<output_case> cases = {
        {"null", "null"},
        {"true", "true"},
        {"false", "false"},
        {"0", "0"},
        {"-0", "-0"},
        {"123", "123"},
        {"-123", "-123"},
        {"0.5", "0.5"},
        {"1e10", "10000000000"},
        {"1E-10", "0.0000000001"},
        {"2.50e1", "25"},
        {"[]", "[]"},
        {"{}", "{}"},
        {"[1,2,3]", "[1,2,3]"},
        {"{\"a\":1,\"b\":2}", "{\"a\":1,\"b\":2}"},
        {"\"abc\"", "\"abc\""},
        {R"("\/")", "\"/\""},
        {R"("A\n\\")", R"("A\n\\")"},
        {R"("\u00e9")", R"("\u00e9")"},                // é через \u
        {"\"\xC3\xA9\"", R"("\u00e9")"},               // é сырыми байтами
        {R"("\uD83D\uDE00")", R"("\ud83d\ude00")"},    // 😀 через \u
        {"\"\xF0\x9F\x98\x80\"", R"("\ud83d\ude00")"}, // 😀 сырыми байтами
        {R"("\u0000")", R"("\u0000")"},
        {R"("\u001f")", R"("\u001f")"},
        {R"("\u007f")", R"("\u007f")"},
        // Кириллический ключ: к л ю ч -> \u043a\u043b\u044e\u0447
        {"{\"\xD0\xBA\xD0\xBB\xD1\x8E\xD1\x87\":1}", "{\"\\u043a\\u043b\\u044e\\u0447\":1}"},
    };

    for (const auto& item : cases) {
        CHECK_MESSAGE(compact(item.input) == item.expected, "input: ", item.input);
    }
}

// Эталонная таблица «вход -> координата ошибки» (§6.2).
TEST_CASE("reference: вход -> координата ошибки") {
    const std::vector<error_case> cases = {
        {"", 1, 1},
        {"{", 1, 2},
        {"[1,", 1, 4},
        {"{\"a\" 1}", 1, 6},
        {"[1,]", 1, 4},
        {"01", 1, 2},
        {"1.", 1, 3},
        {".5", 1, 1},
        {"1e", 1, 3},
        {"+1", 1, 1},
        {"-", 1, 2},
        {"1e400", 1, 1},
        {"{\"a\":1,\"a\":2}", 1, 8},
        {R"("\uD83D")", 1, 2},
        {"[\"\xC3\xA9\",:]", 1, 6}, // столбец в кодовых позициях
    };

    for (const auto& item : cases) {
        CHECK_MESSAGE(([&] {
                          try {
                              reader{}.parse(item.input);
                              return false;
                          } catch (const jilog::syntax_error& error) {
                              return error.where().line == item.line &&
                                     error.where().column == item.column;
                          }
                      })(),
                      "input: ", item.input);
    }
}
