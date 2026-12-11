#include <doctest.h>

#include "lablog/lablog.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace testsupport {
std::filesystem::path make_temp_dir();
void remove_dir(const std::filesystem::path& dir);
std::vector<std::uint8_t> read_file(const std::filesystem::path& path);
} // namespace testsupport

using lablog::logger;

TEST_CASE("summary 14: 100 меток -> сводка, журнал обрезан, переоткрытие") { // §6.1.14
    const auto dir = testsupport::make_temp_dir();
    {
        logger log(dir);
        for (int i = 0; i < 100; ++i) {
            log.record("k" + std::to_string(i), "v" + std::to_string(i));
        }
        log.summary();
        CHECK(log.journal_size() == 16);
        CHECK(std::filesystem::exists(dir / "summary.bin"));

        const auto bytes = testsupport::read_file(dir / "summary.bin");
        REQUIRE(bytes.size() >= 16);
        CHECK(bytes[0] == 'L');
        CHECK(bytes[1] == 'A');
        CHECK(bytes[2] == 'B');
        CHECK(bytes[3] == 'L');
    }
    {
        logger log(dir);
        CHECK(log.size() == 100);
        REQUIRE(log.read("k0").has_value());
        CHECK(*log.read("k0") == "v0");
        REQUIRE(log.read("k99").has_value());
        CHECK(*log.read("k99") == "v99");
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("summary 15: старая сводка + журнал поверх -> итог корректен") { // §6.1.15
    const auto dir = testsupport::make_temp_dir();
    {
        logger log(dir);
        log.record("a", "1");
        log.record("b", "2");
        log.summary(); // сводка: a=1, b=2; журнал пуст
        log.record("c", "3");
        log.erase("a");
        log.record("b", "4");
    }
    {
        logger log(dir);
        CHECK(log.size() == 2);
        CHECK_FALSE(log.read("a").has_value()); // стёрта после сводки
        REQUIRE(log.read("b").has_value());
        CHECK(*log.read("b") == "4"); // перезаписана поверх сводки
        REQUIRE(log.read("c").has_value());
        CHECK(*log.read("c") == "3");
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("compaction 16: T=1 срабатывает на 128-й операции") { // §6.1.16
    const auto dir = testsupport::make_temp_dir();
    {
        logger log(dir);
        for (int i = 0; i < 127; ++i) {
            log.record("k" + std::to_string(i), "v" + std::to_string(i));
        }
        CHECK(log.size() == 127);
        CHECK(log.journal_size() > 16); // до порога уплотнения не было

        log.record("k127", "v127"); // 128-я операция -> compact()
        CHECK(log.size() == 128);
        CHECK(log.journal_size() == 16);
        CHECK(std::filesystem::exists(dir / "summary.bin"));
    }
    {
        logger log(dir);
        CHECK(log.size() == 128);
        REQUIRE(log.read("k0").has_value());
        CHECK(*log.read("k0") == "v0");
        REQUIRE(log.read("k127").has_value());
        CHECK(*log.read("k127") == "v127");
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("compact: явное уплотнение обрезает журнал и сохраняет состояние") {
    const auto dir = testsupport::make_temp_dir();
    {
        logger log(dir);
        log.record("a", "1");
        log.record("b", "2");
        CHECK(log.journal_size() > 16);
        log.compact();
        CHECK(log.journal_size() == 16);
        CHECK(std::filesystem::exists(dir / "summary.bin"));
    }
    {
        logger log(dir);
        CHECK(log.size() == 2);
        CHECK(*log.read("a") == "1");
        CHECK(*log.read("b") == "2");
    }
    testsupport::remove_dir(dir);
}
