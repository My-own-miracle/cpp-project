#include <doctest.h>

#include "jilog/node.hpp"
#include "jilog/reader.hpp"
#include "jilog/writer.hpp"

#include <sstream>
#include <string>

using jilog::node;
using jilog::reader;
using jilog::writer;

namespace {

node parse(const std::string& text) {
    return reader{}.parse(text);
}

std::string compact(const std::string& text) {
    return writer{}.dump(parse(text));
}

std::string pretty(const std::string& text) {
    writer::options options;
    options.pretty = true;
    return writer{options}.dump(parse(text));
}

} // namespace

TEST_CASE("writer: отступный режим — переносы, отступы, пустые контейнеры") { // §6.1.20
    const std::string expected = "{\n"
                                 "  \"a\": [\n"
                                 "    1,\n"
                                 "    2\n"
                                 "  ],\n"
                                 "  \"b\": null\n"
                                 "}\n";
    CHECK(pretty("{\"a\":[1,2],\"b\":null}") == expected);

    CHECK(pretty("[]") == "[]\n");
    CHECK(pretty("{}") == "{}\n");
    CHECK(pretty("true") == "true\n");
    CHECK(pretty("[1]") == "[\n  1\n]\n");
}

TEST_CASE("writer: round-trip parse(dump(n)) == n") { // §6.1.21, C2
    const char* samples[] = {
        "null",
        "true",
        "false",
        "-12",
        "0.5",
        "[]",
        "{}",
        "[[],{},[1]]",
        "[1,2,3]",
        "{\"a\":1,\"b\":[true,null,\"x\"]}",
        "{\"nested\":{\"p\":{\"q\":[1,2,3]}}}",
        "\"A\\n\\\\\"",
        "\"\\u00e9\\uD83D\\uDE00\"",
    };
    for (const char* text : samples) {
        const node original = parse(text);
        CHECK(parse(writer{}.dump(original)) == original);

        writer::options options;
        options.pretty = true;
        CHECK(parse(writer{options}.dump(original)) == original);
    }
}

TEST_CASE("writer: эскейпинг управляющих и не-ASCII (D=1)") { // §6.1.22, §5.3.6
    CHECK(compact(R"("\/")") == R"("/")");

    // é (U+00E9) и DEL (U+007F) экранируются.
    CHECK(compact("\"\xC3\xA9\"") == R"("\u00e9")");
    CHECK(compact("\"\x7F\"") == R"("\u007f")");

    // Управляющие: именованные и \uXXXX.
    CHECK(compact(R"("\b\f\n\r\t")") == R"("\b\f\n\r\t")");
    CHECK(compact(R"("\u0000\u001f")") == R"("\u0000\u001f")");

    // Символ вне BMP — суррогатной парой (строчные hex).
    CHECK(compact(R"("\uD83D\uDE00")") == R"("\ud83d\ude00")");
    CHECK(compact("\"\xF0\x9F\x98\x80\"") == R"("\ud83d\ude00")");

    // Слэш не эскейпится, кавычка и обратный слэш — да.
    CHECK(compact(R"("a/b")") == R"("a/b")");
    CHECK(compact(R"("a\"b\\c")") == R"("a\"b\\c")");
}

TEST_CASE("writer: форма чисел по варианту A=1") { // §6.1.23, §5.3.1, §5.3.4
    CHECK(compact("25") == "25");
    CHECK(compact("25.0") == "25");
    CHECK(compact("2.50e1") == "25");
    CHECK(compact("-0") == "-0");
    CHECK(compact("0") == "0");
    CHECK(compact("0.5") == "0.5");
    CHECK(compact("1e10") == "10000000000");
    CHECK(compact("1E-10") == "0.0000000001");
    CHECK(compact("-12") == "-12");
    CHECK(compact("1e+3") == "1000");
    // Целое значение >= 2^53 выводится как X.0 (ветка «как A=0»).
    CHECK(compact("1e16") == "10000000000000000.0");
}

TEST_CASE("writer: порядок ключей сохраняется, operator<< компактный") { // C6, §5.3.5
    CHECK(compact("{\"b\":1,\"a\":2}") == "{\"b\":1,\"a\":2}");

    std::ostringstream os;
    os << parse("{\"k\":[1,2]}");
    CHECK(os.str() == "{\"k\":[1,2]}");
}
