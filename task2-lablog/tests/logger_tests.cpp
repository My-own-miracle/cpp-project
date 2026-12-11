#include <doctest.h>

#include "lablog/lablog.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace testsupport {
std::filesystem::path make_temp_dir();
void remove_dir(const std::filesystem::path& dir);
} // namespace testsupport

using lablog::logger;

TEST_CASE("logger 1: record/read/erase и прежнее значение") { // §6.1.1
    const auto dir = testsupport::make_temp_dir();
    {
        logger log(dir);
        CHECK_FALSE(log.read("a").has_value());
        CHECK_FALSE(log.record("a", "1").has_value()); // прежнего значения не было
        REQUIRE(log.read("a").has_value());
        CHECK(*log.read("a") == "1");

        const auto previous = log.record("a", "2");
        REQUIRE(previous.has_value());
        CHECK(*previous == "1");
        CHECK(*log.read("a") == "2");

        const auto erased = log.erase("a");
        REQUIRE(erased.has_value());
        CHECK(*erased == "2");
        CHECK_FALSE(log.read("a").has_value());
        CHECK(log.size() == 0);

        // Стирание отсутствующей метки — nullopt и без изменения size().
        CHECK_FALSE(log.erase("missing").has_value());
        CHECK(log.size() == 0);
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("logger 2: size() после record/record/erase/record") { // §6.1.2
    const auto dir = testsupport::make_temp_dir();
    {
        logger log(dir);
        log.record("a", "1");
        log.record("b", "2");
        CHECK(log.size() == 2);
        log.erase("a");
        CHECK(log.size() == 1);
        log.record("a", "3");
        CHECK(log.size() == 2);
        log.record("b", "4"); // перезапись не увеличивает size()
        CHECK(log.size() == 2);
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("logger 3: переоткрытие — мутации живы, tombstone не воскрешает метку") { // §6.1.3
    const auto dir = testsupport::make_temp_dir();
    {
        logger log(dir);
        log.record("a", "1");
        log.record("b", "2");
        log.erase("a");
        CHECK(log.journal_size() > 16);
    }
    {
        logger log(dir);
        CHECK(log.size() == 1);
        CHECK_FALSE(log.read("a").has_value()); // стёртая метка не воскресла
        REQUIRE(log.read("b").has_value());
        CHECK(*log.read("b") == "2");

        // После tombstone метку можно записать заново.
        log.record("a", "3");
        CHECK(*log.read("a") == "3");
    }
    {
        logger log(dir);
        CHECK(log.size() == 2);
        CHECK(*log.read("a") == "3");
        CHECK(*log.read("b") == "2");
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("logger: read доступен на const-объекте") {
    const auto dir = testsupport::make_temp_dir();
    {
        logger log(dir);
        log.record("a", "1");
        const logger& view = log;
        REQUIRE(view.read("a").has_value());
        CHECK(*view.read("a") == "1");
        CHECK(view.size() == 1);
    }
    testsupport::remove_dir(dir);
}
