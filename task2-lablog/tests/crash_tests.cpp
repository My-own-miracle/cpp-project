#include <doctest.h>

#include "lablog/lablog.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace testsupport {
std::filesystem::path make_temp_dir();
void remove_dir(const std::filesystem::path& dir);
} // namespace testsupport

using lablog::config;
using lablog::io_error;
using lablog::logger;

namespace {

void seed_ab(const std::filesystem::path& dir) {
    logger log(dir);
    log.record("a", "1");
    log.record("b", "2");
}

void check_ab(const std::filesystem::path& dir) {
    logger log(dir);
    CHECK(log.size() == 2);
    REQUIRE(log.read("a").has_value());
    CHECK(*log.read("a") == "1");
    REQUIRE(log.read("b").has_value());
    CHECK(*log.read("b") == "2");
    CHECK_FALSE(log.read("c").has_value());
}

} // namespace

TEST_CASE("crash 6.3: половина записи -> io_error и откат") { // §6.3
    const auto dir = testsupport::make_temp_dir();
    seed_ab(dir);
    {
        config cfg;
        cfg.fault_write_bytes = 5; // меньше кадра записи (~19 байт)
        logger log(dir, cfg);
        CHECK_THROWS_AS(log.record("c", "3"), io_error);
        CHECK(log.size() == 2); // мутация не применена в памяти
        CHECK_FALSE(log.read("c").has_value());
    }
    check_ab(dir); // журнал откатан, c отсутствует
    testsupport::remove_dir(dir);
}

TEST_CASE("crash 6.3: запись без fsync -> io_error и откат") { // §6.3
    const auto dir = testsupport::make_temp_dir();
    seed_ab(dir);
    {
        config cfg;
        cfg.fault_write_bytes = 1024; // запись целиком, но до fsync
        cfg.fault_after_fsync = false;
        logger log(dir, cfg);
        CHECK_THROWS_AS(log.record("c", "3"), io_error);
        CHECK(log.size() == 2);
    }
    check_ab(dir); // считается потерянной при «крахе» до fsync
    testsupport::remove_dir(dir);
}

TEST_CASE("crash 6.3: запись с fsync -> io_error, но запись пережила переоткрытие") { // §6.3
    const auto dir = testsupport::make_temp_dir();
    seed_ab(dir);
    {
        config cfg;
        cfg.fault_write_bytes = 1024;
        cfg.fault_after_fsync = true;
        logger log(dir, cfg);
        CHECK_THROWS_AS(log.record("c", "3"), io_error);
        CHECK(log.size() == 2); // память не применена (исключение)
    }
    {
        // fsync — точка фиксации: записанное переживает «крах».
        logger log(dir);
        CHECK(log.size() == 3);
        REQUIRE(log.read("c").has_value());
        CHECK(*log.read("c") == "3");
        CHECK(*log.read("a") == "1");
        CHECK(*log.read("b") == "2");
    }
    testsupport::remove_dir(dir);
}
