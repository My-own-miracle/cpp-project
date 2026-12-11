#include <doctest.h>

#include "jilog/node.hpp"

#include <string>
#include <utility>

using jilog::node;
using jilog::type_error;

namespace {

node sample_table() {
    node table = node::make_table();
    table.set("name", node::make_text("t-04"));
    node readings = node::make_list();
    readings.push_back(node::make_number(1.0));
    readings.push_back(node::make_number(2.5));
    table.set("readings", std::move(readings));
    table.set("ok", node::make_flag(true));
    return table;
}

} // namespace

TEST_CASE("node: шесть видов и фабрики") {
    CHECK(node::make_blank().get_kind() == node::kind::blank);
    CHECK(node::make_flag(true).get_kind() == node::kind::flag);
    CHECK(node::make_number(1.0).get_kind() == node::kind::number);
    CHECK(node::make_text("x").get_kind() == node::kind::text);
    CHECK(node::make_list().get_kind() == node::kind::list);
    CHECK(node::make_table().get_kind() == node::kind::table);

    CHECK(node::make_flag(true).as_flag() == true);
    CHECK(node::make_number(-3.5).as_number() == -3.5);
    CHECK(node::make_text("hi").as_text() == "hi");
    CHECK(node::make_list().empty());
    CHECK(node::make_table().empty());
}

TEST_CASE("node: глубокое копирование не разделяет вложенные данные") { // §6.1.24
    node original = sample_table();
    node copy = original;

    // Мутируем вложенный список в копии.
    copy["readings"].push_back(node::make_number(99.0));
    // Мутируем таблицу копии на верхнем уровне.
    copy.set("extra", node::make_flag(false));

    CHECK(copy["readings"].size() == 3);
    CHECK(original["readings"].size() == 2); // оригинал не тронут
    CHECK(original.size() == 3);
    CHECK(copy.size() == 4);
    CHECK(original != copy);
}

TEST_CASE("node: перемещение оставляет источник в валидном пустом состоянии") { // §6.1.25
    node source = sample_table();
    CHECK(source.size() == 3);

    node moved = std::move(source);
    CHECK(moved.get_kind() == node::kind::table);
    CHECK(moved.size() == 3);
    CHECK(moved["name"].as_text() == "t-04");

    // Источник — валидный пустой (blank) узел.
    CHECK(source.get_kind() == node::kind::blank);
    CHECK(source.size() == 0);

    // Перемещение в существующий узел тоже очищает источник.
    node other = node::make_list();
    other = std::move(moved);
    CHECK(other.get_kind() == node::kind::table);
    CHECK(moved.get_kind() == node::kind::blank);
}

TEST_CASE("node: поведение operator[] и типизированного доступа") { // §6.1.26
    node list = node::make_list();
    list.push_back(node::make_number(10.0));

    CHECK_THROWS_AS(list[1], std::out_of_range);
    CHECK_THROWS_AS(list["key"], type_error);

    node table = sample_table();
    CHECK_THROWS_AS(table["missing"], std::out_of_range);
    CHECK_THROWS_AS(table[0], type_error);
    CHECK(table["ok"].as_flag() == true);

    node number = node::make_number(1.0);
    CHECK_THROWS_AS(number.as_flag(), type_error);
    CHECK_THROWS_AS(number.as_text(), type_error);
    CHECK_THROWS_AS(number[0], type_error);

    node blank;
    CHECK_THROWS_AS(blank.as_number(), type_error);
    CHECK(blank.size() == 0);
}

TEST_CASE("node: operator== глубокое, порядок ключей таблицы значим") { // §6.1.27
    node a = node::make_table();
    a.set("x", node::make_number(1.0));
    a.set("y", node::make_number(2.0));

    node b = node::make_table();
    b.set("x", node::make_number(1.0));
    b.set("y", node::make_number(2.0));
    CHECK(a == b);

    node c = node::make_table();
    c.set("y", node::make_number(2.0));
    c.set("x", node::make_number(1.0));
    CHECK(a != c); // тот же набор, другой порядок вставки

    node d = node::make_table();
    d.set("x", node::make_number(1.0));
    d.set("y", node::make_number(3.0));
    CHECK(a != d); // другое значение

    node list1 = node::make_list();
    list1.push_back(node::make_number(1.0));
    node list2 = node::make_list();
    list2.push_back(node::make_number(1.0));
    CHECK(list1 == list2);

    CHECK(node::make_text("a") == node::make_text("a"));
    CHECK(node::make_text("a") != node::make_text("b"));
    CHECK(node::make_blank() == node::make_blank());
    CHECK(node::make_flag(false) == node::make_flag(false));
}

TEST_CASE("node: set запрещает повтор ключа (B=2)") {
    node table = node::make_table();
    table.set("a", node::make_number(1.0));
    CHECK_THROWS_AS(table.set("a", node::make_number(2.0)), type_error);
    CHECK(table.size() == 1);
    CHECK(table["a"].as_number() == 1.0);
}
