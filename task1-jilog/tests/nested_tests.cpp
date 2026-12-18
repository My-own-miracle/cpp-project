#include <doctest.h>

#include "jilog/node.hpp"

#include <string>

using jilog::node;

// Фидбэк: искать/считать сложность нужно не на одном уровне, а на нескольких.
// Здесь — корректность поиска по вложенной цепочке таблиц глубины depth.

TEST_CASE("nested: поиск по пути из depth уровней таблиц") {
    constexpr int depth = 64;

    node current = node::make_table();
    current.set("leaf", node::make_number(123.0));
    for (int level = depth - 1; level >= 0; --level) {
        node parent = node::make_table();
        parent.set("level" + std::to_string(level), std::move(current));
        current = std::move(parent);
    }

    const node* cursor = &current;
    for (int level = 0; level < depth; ++level) {
        cursor = &(*cursor)["level" + std::to_string(level)];
    }
    CHECK((*cursor)["leaf"].as_number() == 123.0);
}

TEST_CASE("nested: независимый поиск на каждом из нескольких уровней") {
    constexpr int depth = 20;
    constexpr int width = 50;

    // Каждый уровень — таблица из width ключей-таблиц плюс маркер уровня.
    node current = node::make_table();
    current.set("marker", node::make_number(depth));
    for (int level = depth - 1; level >= 0; --level) {
        node parent = node::make_table();
        for (int i = 0; i < width; ++i) {
            parent.set("sibling" + std::to_string(i), node::make_number(i));
        }
        parent.set("child", std::move(current));
        parent.set("marker", node::make_number(level));
        current = std::move(parent);
    }

    const node* cursor = &current;
    for (int level = 0; level < depth; ++level) {
        CHECK((*cursor)["marker"].as_number() == static_cast<double>(level));
        CHECK((*cursor)["sibling7"].as_number() == 7.0);
        cursor = &(*cursor)["child"];
    }
    CHECK((*cursor)["marker"].as_number() == static_cast<double>(depth));
}
