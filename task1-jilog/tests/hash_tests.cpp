#include <doctest.h>

#include "jilog/node.hpp"

#include <string>

using jilog::node;

TEST_CASE("C5: таблица из 100000 ключей — поиск и порядок вставки") {
    constexpr int count = 100000;
    node table = node::make_table();
    for (int i = 0; i < count; ++i) {
        table.set("k" + std::to_string(i), node::make_number(i));
    }
    CHECK(table.size() == static_cast<std::size_t>(count));

    CHECK(table["k0"].as_number() == 0.0);
    CHECK(table["k50000"].as_number() == 50000.0);
    CHECK(table["k99999"].as_number() == 99999.0);

    CHECK(table.key_at(0) == "k0");
    CHECK(table.key_at(static_cast<std::size_t>(count) - 1) == "k99999");

    CHECK_THROWS_AS(table["missing"], std::out_of_range);
}
