#include <doctest.h>

#include "jilog/jilog.hpp"

#include <sstream>
#include <string>
#include <type_traits>
#include <utility>

using jilog::error;
using jilog::node;
using jilog::reader;
using jilog::syntax_error;
using jilog::type_error;
using jilog::writer;

// Покрытие реализации публичных функций (фидбэк: «тесты на реализацию функций»).

TEST_CASE("api: node фабрики выставляют вид и значение") {
    CHECK(node::make_blank().get_kind() == node::kind::blank);
    CHECK(node::make_flag(true).get_kind() == node::kind::flag);
    CHECK(node::make_flag(true).as_flag() == true);
    CHECK(node::make_number(2.5).get_kind() == node::kind::number);
    CHECK(node::make_number(2.5).as_number() == 2.5);
    CHECK(node::make_text("hi").get_kind() == node::kind::text);
    CHECK(node::make_text("hi").as_text() == "hi");
    CHECK(node::make_list().get_kind() == node::kind::list);
    CHECK(node::make_table().get_kind() == node::kind::table);
}

TEST_CASE("api: node список — push_back, operator[], size, empty") {
    node list = node::make_list();
    CHECK(list.empty());
    list.push_back(node::make_number(1.0));
    list.push_back(node::make_number(2.0));
    CHECK(list.size() == 2);
    CHECK(list[0].as_number() == 1.0);
    CHECK(list[1].as_number() == 2.0);

    // Мутирующий доступ.
    list[0] = node::make_number(10.0);
    CHECK(list[0].as_number() == 10.0);
    CHECK_THROWS_AS(list[2], std::out_of_range);
    CHECK_THROWS_AS(list["k"], type_error);
}

TEST_CASE("api: node таблица — set, operator[], key_at, value_at") {
    node table = node::make_table();
    table.set("a", node::make_number(1.0));
    table.set("b", node::make_text("x"));
    CHECK(table.size() == 2);
    CHECK(table.key_at(0) == "a");
    CHECK(table.key_at(1) == "b");
    CHECK(table.value_at(0).as_number() == 1.0);
    CHECK(table.value_at(1).as_text() == "x");
    CHECK(table["a"].as_number() == 1.0);

    table["a"] = node::make_number(42.0);
    CHECK(table["a"].as_number() == 42.0);

    CHECK_THROWS_AS(table.set("a", node::make_number(0.0)), type_error);
    CHECK_THROWS_AS(table["missing"], std::out_of_range);
    CHECK_THROWS_AS(table[0], type_error);
    CHECK_THROWS_AS(table.key_at(2), std::out_of_range);
    CHECK_THROWS_AS(table.value_at(2), std::out_of_range);
}

TEST_CASE("api: node копирование, перемещение, сравнение") {
    node original = node::make_table();
    original.set("k", node::make_list());

    node copy = original;
    copy["k"].push_back(node::make_number(1.0));
    CHECK(original["k"].empty()); // глубокая копия

    node moved = std::move(copy);
    CHECK(moved["k"].size() == 1);
    CHECK(copy.get_kind() == node::kind::blank);

    node assigned;
    assigned = original;
    CHECK(assigned == original);
    CHECK(assigned != moved);

    node move_assigned;
    move_assigned = std::move(assigned);
    CHECK(move_assigned == original);
    CHECK(assigned.get_kind() == node::kind::blank);
}

TEST_CASE("api: reader — опции, parse, parse_stream") {
    CHECK(reader{}.opts().max_depth == 160);
    CHECK(reader{reader::options{7}}.opts().max_depth == 7);

    const node value = reader{}.parse("[1,2,3]");
    CHECK(value.size() == 3);

    std::istringstream in("{\"a\":true}");
    const node from_stream = reader{}.parse_stream(in);
    CHECK(from_stream["a"].as_flag() == true);
}

TEST_CASE("api: writer — опции, dump, operator<<") {
    CHECK(writer{}.opts().pretty == false);
    CHECK(writer{}.opts().indent == 2);
    CHECK(writer{}.opts().escape_non_ascii == true);

    const node value = reader{}.parse("{\"a\":[1,2]}");
    CHECK(writer{}.dump(value) == "{\"a\":[1,2]}");

    writer::options pretty;
    pretty.pretty = true;
    CHECK(writer{pretty}.dump(value) == "{\n  \"a\": [\n    1,\n    2\n  ]\n}\n");

    std::ostringstream os;
    os << value;
    CHECK(os.str() == "{\"a\":[1,2]}");
}

TEST_CASE("api: иерархия ошибок и координаты") {
    static_assert(std::is_base_of_v<error, syntax_error>);
    static_assert(std::is_base_of_v<error, type_error>);
    static_assert(std::is_base_of_v<std::exception, error>);

    try {
        reader{}.parse("{\"a\" 1}");
        FAIL("ожидалось syntax_error");
    } catch (const syntax_error& e) {
        CHECK(e.where().line == 1);
        CHECK(e.where().column == 6);
        CHECK(std::string(e.what()).find("ЖИ-1: строка 1, столбец 6:") == 0);
    }

    // Ошибка разбора ловится как базовый error и как std::exception.
    CHECK_THROWS_AS(reader{}.parse("{"), error);
    CHECK_THROWS_AS(reader{}.parse("{"), std::exception);
    CHECK_THROWS_AS(node::make_number(1.0).as_flag(), type_error);
    CHECK_THROWS_AS(node::make_number(1.0).as_flag(), error);
}
