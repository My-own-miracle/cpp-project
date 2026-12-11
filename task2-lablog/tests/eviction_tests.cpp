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
using lablog::logger;

TEST_CASE("eviction 17: > ram_limit — size() не падает, read вытесненной с диска") { // §6.1.17
    const auto dir = testsupport::make_temp_dir();
    config cfg;
    cfg.ram_limit = 4; // вмещает 2 записи: (метка 1 + значение 1) * 2
    {
        logger log(dir, cfg);
        log.record("a", "1");
        log.record("b", "2");
        log.record("c", "3");
        CHECK(log.size() == 3);            // данные остаются, метки не пропадают
        CHECK_FALSE(log.is_resident("a")); // самая старая вытеснена из ОЗУ
        CHECK(log.is_resident("b"));
        CHECK(log.is_resident("c"));

        REQUIRE(log.read("a").has_value()); // читается с диска
        CHECK(*log.read("a") == "1");
        CHECK(log.size() == 3);
    }
    {
        // Переоткрытие с большим лимитом: всё на диске, ничего не потеряно.
        logger log(dir);
        CHECK(log.size() == 3);
        REQUIRE(log.read("a").has_value());
        CHECK(*log.read("a") == "1");
        CHECK(*log.read("b") == "2");
        CHECK(*log.read("c") == "3");
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("eviction 18: порядок FIFO наблюдаем через is_resident") { // §6.1.18
    const auto dir = testsupport::make_temp_dir();
    config cfg;
    cfg.ram_limit = 4;
    {
        logger log(dir, cfg);
        log.record("a", "1");
        log.record("b", "2");
        CHECK(log.is_resident("a"));
        CHECK(log.is_resident("b"));

        log.record("c", "3"); // вытесняется a (самая старая)
        CHECK_FALSE(log.is_resident("a"));
        CHECK(log.is_resident("b"));
        CHECK(log.is_resident("c"));

        log.record("d", "4"); // вытесняется b
        CHECK_FALSE(log.is_resident("b"));
        CHECK(log.is_resident("c"));
        CHECK(log.is_resident("d"));

        log.record("e", "5"); // вытесняется c
        CHECK_FALSE(log.is_resident("c"));
        CHECK(log.is_resident("d"));
        CHECK(log.is_resident("e"));

        // Вытесненные значения доступны с диска.
        CHECK(*log.read("a") == "1");
        CHECK(*log.read("b") == "2");
        CHECK(*log.read("c") == "3");
    }
    testsupport::remove_dir(dir);
}
