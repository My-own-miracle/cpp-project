#include <doctest.h>

#include "lablog/lablog.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <random>
#include <string>

namespace testsupport {
std::filesystem::path make_temp_dir();
void remove_dir(const std::filesystem::path& dir);
} // namespace testsupport

using lablog::logger;

namespace {

void compare_state(const logger& log, const std::map<std::string, std::string>& model) {
    CHECK(log.size() == model.size());

    auto it = log.begin();
    std::size_t count = 0;
    for (const auto& [key, value] : model) {
        REQUIRE(it != log.end());
        const auto item = *it;
        CHECK(item.key == key);
        REQUIRE(item.value.has_value());
        CHECK(*item.value == value);
        ++it;
        ++count;
    }
    CHECK(it == log.end());
    CHECK(count == model.size());
}

} // namespace

TEST_CASE("oracle 6.2: случайные операции совпадают с моделью, несколько seed") {
    for (const unsigned seed : {1U, 2U, 3U}) {
        const auto dir = testsupport::make_temp_dir();
        std::map<std::string, std::string> model;
        {
            logger log(dir);
            std::mt19937 rng(seed);
            for (int step = 0; step < 2000; ++step) {
                const unsigned op = static_cast<unsigned>(rng() % 3U);
                const std::string key = "k" + std::to_string(rng() % 20U);
                if (op == 0U) {
                    const std::string value = "v" + std::to_string(rng() % 1000U);
                    const auto previous = log.record(key, value);
                    const auto it = model.find(key);
                    if (it == model.end()) {
                        CHECK_FALSE(previous.has_value());
                    } else {
                        REQUIRE(previous.has_value());
                        CHECK(*previous == it->second);
                    }
                    model[key] = value;
                } else if (op == 1U) {
                    const auto erased = log.erase(key);
                    const auto it = model.find(key);
                    if (it == model.end()) {
                        CHECK_FALSE(erased.has_value());
                    } else {
                        REQUIRE(erased.has_value());
                        CHECK(*erased == it->second);
                        model.erase(it);
                    }
                } else {
                    const auto value = log.read(key);
                    const auto it = model.find(key);
                    if (it == model.end()) {
                        CHECK_FALSE(value.has_value());
                    } else {
                        REQUIRE(value.has_value());
                        CHECK(*value == it->second);
                    }
                }
                CHECK(log.size() == model.size());
                if (step % 50 == 0) {
                    compare_state(log, model);
                }
            }
            compare_state(log, model);
        }
        {
            // Переоткрытие: состояние совпадает с моделью.
            logger log(dir);
            compare_state(log, model);
        }
        testsupport::remove_dir(dir);
    }
}
