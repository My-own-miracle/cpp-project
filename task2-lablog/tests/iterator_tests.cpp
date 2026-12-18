#include <doctest.h>

#include "lablog/lablog.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace testsupport {
std::filesystem::path make_temp_dir();
void remove_dir(const std::filesystem::path& dir);
} // namespace testsupport

using lablog::logger;

TEST_CASE("iterator 4: отсортированный обход, полный диапазон") { // §6.1.4, C6
    const auto dir = testsupport::make_temp_dir();
    {
        logger log(dir);
        log.record("c", "3");
        log.record("a", "1");
        log.record("b", "2");

        std::vector<std::string> keys;
        std::vector<std::string> values;
        for (const auto& item : log) {
            keys.push_back(item.key);
            REQUIRE(item.value.has_value());
            values.push_back(*item.value);
        }
        CHECK(keys == std::vector<std::string>{"a", "b", "c"});
        CHECK(values == std::vector<std::string>{"1", "2", "3"});

        std::size_t count = 0;
        for (auto it = log.begin(); it != log.end(); ++it) {
            ++count;
            CHECK((*it).value.has_value());
        }
        CHECK(count == 3);
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("iterator 5: диапазон [from, to)") { // §6.1.5, S=1
    const auto dir = testsupport::make_temp_dir();
    {
        logger log(dir);
        for (const char* key : {"a", "b", "c", "d", "e"}) {
            log.record(key, std::string("v") + key);
        }

        const auto collect = [&log](const std::string& from, const std::string& to) {
            std::vector<std::string> keys;
            auto [begin_it, end_it] = log.range(from, to);
            for (auto it = begin_it; it != end_it; ++it) {
                keys.push_back((*it).key);
            }
            return keys;
        };

        CHECK(collect("b", "d") == std::vector<std::string>{"b", "c"});
        CHECK(collect("b", "c") == std::vector<std::string>{"b"});
        CHECK(collect("a", "f") == std::vector<std::string>{"a", "b", "c", "d", "e"});
        CHECK(collect("x", "z").empty());
        CHECK(collect("b", "b").empty());
        CHECK(collect("c", "b").empty());
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("iterator 6: C5 — набор меток фиксируется, значение читается сейчас") { // §6.1.6
    const auto dir = testsupport::make_temp_dir();
    {
        logger log(dir);
        log.record("a", "1");
        log.record("b", "2");

        auto it = log.begin(); // снимок множества: {a, b}

        log.erase("a");       // метка стёрта после создания итератора
        log.record("c", "3"); // новая метка не должна попасть в снимок

        std::vector<std::string> keys;
        std::vector<std::optional<std::string>> values;
        for (; it != log.end(); ++it) {
            keys.push_back((*it).key);
            values.push_back((*it).value);
        }
        CHECK(keys == std::vector<std::string>{"a", "b"}); // c отсутствует
        REQUIRE(values.size() == 2);
        CHECK_FALSE(values[0].has_value()); // a стёрта -> nullopt
        REQUIRE(values[1].has_value());
        CHECK(*values[1] == "2");

        // Значение читается на момент обращения: перезапись видна.
        log.record("a", "9");
        auto fresh = log.begin();
        bool found = false;
        for (; fresh != log.end(); ++fresh) {
            if ((*fresh).key == "a") {
                found = true;
                REQUIRE((*fresh).value.has_value());
                CHECK(*(*fresh).value == "9");
            }
        }
        CHECK(found);
    }
    testsupport::remove_dir(dir);
}
