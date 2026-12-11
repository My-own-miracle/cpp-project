#include <doctest.h>

#include "jilog/error.hpp"
#include "jilog/node.hpp"
#include "jilog/reader.hpp"
#include "jilog/writer.hpp"

#include <cmath>
#include <cstddef>
#include <functional>
#include <string>

using jilog::node;
using jilog::reader;
using jilog::writer;

// Тестовый помощник (реализация в tests/test_util.cpp).
void expect_syntax_at(const std::function<void()>& fn, std::size_t line, std::size_t column);

namespace {

std::string compact(const std::string& text) {
    return writer{}.dump(reader{}.parse(text));
}

node parse(const std::string& text) {
    return reader{}.parse(text);
}

} // namespace

TEST_CASE("§5.3.1: A=1 — все числа double, формы 25 / 25.0 / 2.5e+1 совпадают") {
    const node a = parse("25");
    const node b = parse("25.0");
    const node c = parse("2.5e1");
    CHECK(a.get_kind() == node::kind::number);
    CHECK(b.get_kind() == node::kind::number);
    CHECK(c.get_kind() == node::kind::number);
    CHECK(a.as_number() == 25.0);
    CHECK(b.as_number() == 25.0);
    CHECK(c.as_number() == 25.0);
    CHECK(compact("25") == "25");
    CHECK(compact("25.0") == "25");
    CHECK(compact("2.5e1") == "25");
}

TEST_CASE("§5.3.2: для A=1 литерал -0 — именно минус-ноль") {
    const node value = parse("-0");
    CHECK(value.as_number() == 0.0);
    CHECK(std::signbit(value.as_number()) == true);
    CHECK(compact("-0") == "-0");
}

TEST_CASE("§5.3.3: столбец считается в кодовых позициях, не в байтах") {
    // é — две байтовые позиции, но одна кодовая: ошибка на столбце 6.
    expect_syntax_at([] { parse("[\"\xC3\xA9\",:]"); }, 1, 6);
}

TEST_CASE("§5.3.4: экспонента и хвостовые нули нормируются при выводе") {
    CHECK(compact("2.5e1") == "25");
    CHECK(compact("0.500") == "0.5");
    CHECK(compact("1E-10") == "0.0000000001");
}

TEST_CASE("§5.3.5: ключи не сортируются при выводе (порядок вставки)") {
    CHECK(compact("{\"b\":1,\"a\":2}") == "{\"b\":1,\"a\":2}");
    CHECK(parse("{\"b\":1,\"a\":2}").key_at(0) == "b");
}

TEST_CASE("§5.3.6: \\/ не сохраняется в выводе — '/' не эскейпится") {
    CHECK(compact(R"("\/")") == "\"/\"");
}

TEST_CASE("§5.3.7: одиночный суррогат — ошибка с координатой") {
    expect_syntax_at([] { parse(R"("\uD83D")"); }, 1, 2);
    expect_syntax_at([] { parse(R"("\uDE00")"); }, 1, 2);
    expect_syntax_at([] { parse(R"("\uDE00\uD83D")"); }, 1, 2);
}

TEST_CASE("§5.3.8: overflow — ошибка, underflow — 0.0 (не inf/мусор)") {
    expect_syntax_at([] { parse("1e400"); }, 1, 1);
    CHECK(parse("1e-400").as_number() == 0.0);
}

TEST_CASE("§5.3.9: комментарии и висячие запятые не части ЖИ-1 при C=0") {
    expect_syntax_at([] { parse("[1,]"); }, 1, 4);
    expect_syntax_at([] { parse("[1,//x\n]"); }, 1, 4);
}

TEST_CASE("§5.3.10: max_depth касается и таблиц, не только списков") {
    const reader shallow{reader::options{1}};
    expect_syntax_at([&] { shallow.parse("{\"k\":{\"k\":1}}"); }, 1, 6);
}
