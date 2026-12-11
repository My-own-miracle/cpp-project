#include <doctest.h>

#include "jilog/error.hpp"
#include "jilog/node.hpp"
#include "jilog/reader.hpp"

#include <cmath>
#include <cstddef>
#include <functional>
#include <sstream>
#include <string>

using jilog::node;
using jilog::reader;
using jilog::syntax_error;

// Тестовый помощник (реализация в tests/test_util.cpp).
void expect_syntax_at(const std::function<void()>& fn, std::size_t line, std::size_t column);

namespace {

node parse(const std::string& text) {
    return reader{}.parse(text);
}

std::string nested_lists(std::size_t depth) {
    return std::string(depth, '[') + std::string(depth, ']');
}

} // namespace

TEST_CASE("reader: шесть типов узлов на верхнем уровне") { // §6.1.1
    CHECK(parse("null").get_kind() == node::kind::blank);
    CHECK(parse("true").get_kind() == node::kind::flag);
    CHECK(parse("false").get_kind() == node::kind::flag);
    CHECK(parse("123").get_kind() == node::kind::number);
    CHECK(parse("\"x\"").get_kind() == node::kind::text);
    CHECK(parse("[]").get_kind() == node::kind::list);
    CHECK(parse("{}").get_kind() == node::kind::table);
    CHECK(parse("true").as_flag() == true);
    CHECK(parse("false").as_flag() == false);
}

TEST_CASE("reader: числа по варианту A=1 (все double)") { // §6.1.2, §5.3.1
    CHECK(parse("0").as_number() == 0.0);
    CHECK(parse("123").as_number() == 123.0);
    CHECK(parse("-123").as_number() == -123.0);
    CHECK(parse("0.5").as_number() == 0.5);
    CHECK(parse("1e10").as_number() == 1e10);
    CHECK(parse("1E-10").as_number() == 1e-10);
    CHECK(parse("1e+3").as_number() == 1000.0);
    CHECK(parse("2.50e1").as_number() == 25.0);

    // Все три лексические формы одного значения дают одно и то же число.
    CHECK(parse("25").as_number() == parse("25.0").as_number());
    CHECK(parse("25").as_number() == parse("2.5e1").as_number());

    // -0 хранится как вещественный минус-ноль (A = 1).
    const node minus_zero = parse("-0");
    CHECK(minus_zero.as_number() == 0.0);
    CHECK(std::signbit(minus_zero.as_number()) == true);
}

TEST_CASE("reader: пустые и одноэлементные контейнеры") { // §6.1.3
    CHECK(parse("[]").empty());
    CHECK(parse("{}").empty());
    const node single = parse("[42]");
    REQUIRE(single.size() == 1);
    CHECK(single[0].as_number() == 42.0);
}

TEST_CASE("reader: все escape-последовательности") { // §6.1.4
    const node value = parse(R"("\"\\\/\b\f\n\r\t")");
    const std::string expected = {'"', '\\', '/', '\b', '\f', '\n', '\r', '\t'};
    CHECK(value.as_text() == expected);
}

TEST_CASE("reader: \\u-escape, суррогатные пары и ошибки") { // §6.1.5
    CHECK(parse(R"("\u0041")").as_text() == "A");

    const node emoji = parse(R"("\uD83D\uDE00")");
    CHECK(emoji.as_text() == std::string("\xF0\x9F\x98\x80", 4));

    expect_syntax_at([] { parse(R"("\uDE00\uD83D")"); }, 1, 2); // обратный порядок
    expect_syntax_at([] { parse(R"("\uD83D")"); }, 1, 2);       // сирота-старший
    expect_syntax_at([] { parse(R"("\uDE00")"); }, 1, 2);       // сирота-младший
    expect_syntax_at([] { parse(R"("\u12")"); }, 1, 2);         // обрыв hex
    expect_syntax_at([] { parse(R"("\x41")"); }, 1, 2);         // неизвестный escape
}

TEST_CASE("reader: NUL и LF внутри строки сохраняются") { // §6.1.6
    const node value = parse(R"("a\u0000b\nc")");
    const std::string& text = value.as_text();
    REQUIRE(text.size() == 5);
    CHECK(text[0] == 'a');
    CHECK(text[1] == '\0');
    CHECK(text[2] == 'b');
    CHECK(text[3] == '\n');
    CHECK(text[4] == 'c');
}

TEST_CASE("reader: глубина по умолчанию E, границы") {              // §6.1.7
    CHECK(parse(nested_lists(159)).get_kind() == node::kind::list); // E - 1
    expect_syntax_at([&] { parse(nested_lists(161)); }, 1, 161);    // E + 1
}

TEST_CASE("reader: пробельные знаки, CR не сдвигает столбец") { // §6.1.8
    const node list = parse("\r\n\t [ 1 ,\r\n 2 ] \n");
    REQUIRE(list.size() == 2);
    CHECK(list[1].as_number() == 2.0);

    // Ошибка после CR: столбец остаётся прежним.
    expect_syntax_at([] { parse("\r,"); }, 1, 1);
}

TEST_CASE("reader: отрицательные случаи с координатами") { // §6.1.10
    expect_syntax_at([] { parse(""); }, 1, 1);
    expect_syntax_at([] { parse("{"); }, 1, 2);
    expect_syntax_at([] { parse("[1,"); }, 1, 4);
    expect_syntax_at([] { parse("{\"a\" 1}"); }, 1, 6);
    expect_syntax_at([] { parse("[1,]"); }, 1, 4);
    expect_syntax_at([] { parse("{\"a\":1,}"); }, 1, 8);
}

TEST_CASE("reader: некорректные числовые литералы") { // §6.1.11
    expect_syntax_at([] { parse("01"); }, 1, 2);
    expect_syntax_at([] { parse("1."); }, 1, 3);
    expect_syntax_at([] { parse(".5"); }, 1, 1);
    expect_syntax_at([] { parse("1e"); }, 1, 3);
    expect_syntax_at([] { parse("+1"); }, 1, 1);
    expect_syntax_at([] { parse("NaN"); }, 1, 1);
    expect_syntax_at([] { parse("Infinity"); }, 1, 1);
    expect_syntax_at([] { parse("-"); }, 1, 2);
}

TEST_CASE("reader: диапазон double (overflow/underflow)") { // §6.1.12, §5.3.8
    expect_syntax_at([] { parse("1e400"); }, 1, 1);
    const node underflow = parse("1e-400");
    CHECK(underflow.as_number() == 0.0);
}

TEST_CASE("reader: обрезанный UTF-8 в строке и вне строки") { // §6.1.13
    std::string in_string = "\"";
    in_string.push_back(static_cast<char>(0xC3));
    in_string.push_back('"');
    expect_syntax_at([&] { parse(in_string); }, 1, 2);

    std::string outside;
    outside.push_back(static_cast<char>(0xC3));
    expect_syntax_at([&] { parse(outside); }, 1, 1);
}

TEST_CASE("reader: таблица без значения, двойное двоеточие, bare key") { // §6.1.14
    expect_syntax_at([] { parse("{\"a\"}"); }, 1, 5);
    expect_syntax_at([] { parse("{\"a\"::1}"); }, 1, 6);
    expect_syntax_at([] { parse("{a:1}"); }, 1, 2);
}

TEST_CASE("reader: хвостовой мусор после значения") { // §6.1.15
    expect_syntax_at([] { parse("null null"); }, 1, 6);
    expect_syntax_at([] { parse("1 2"); }, 1, 3);
}

TEST_CASE("reader: шаблон диагностики и координата в кодовых позициях") { // §6.1.16, §5.3.3
    // é = два байта в UTF-8, но одна кодовая позиция: столбец не «съезжает».
    const std::string text = "[\"\xC3\xA9\",:]";
    expect_syntax_at([&] { parse(text); }, 1, 6);
}

TEST_CASE("reader: B=2 — повтор ключа, в т.ч. вложенный") { // §6.1.17
    expect_syntax_at([] { parse("{\"a\":1,\"a\":2,\"b\":3}"); }, 1, 8);
    expect_syntax_at([] { parse("{\"a\":{\"x\":1,\"x\":2}}"); }, 1, 13);
}

TEST_CASE("reader: порядок ключей — порядок вставки") { // C6, §5.3.5
    const node table = parse("{\"b\":1,\"a\":2}");
    REQUIRE(table.size() == 2);
    CHECK(table.key_at(0) == "b");
    CHECK(table.key_at(1) == "a");
    CHECK(table["a"].as_number() == 2.0);
    CHECK(table["b"].as_number() == 1.0);
}

TEST_CASE("reader: max_depth применяется и к таблицам") { // §5.3.10
    const reader shallow{reader::options{1}};
    CHECK(shallow.parse("{\"k\":1}").get_kind() == node::kind::table);
    expect_syntax_at([&] { shallow.parse("{\"k\":{\"k\":1}}"); }, 1, 6);
}

TEST_CASE("reader: parse_stream эквивалентен parse") {
    std::istringstream in("{\"a\":[1,2,3],\"b\":true}");
    const node from_stream = reader{}.parse_stream(in);
    const node from_text = parse("{\"a\":[1,2,3],\"b\":true}");
    CHECK(from_stream == from_text);
    REQUIRE(from_stream["a"].size() == 3);
    CHECK(from_stream["a"][2].as_number() == 3.0);
}
