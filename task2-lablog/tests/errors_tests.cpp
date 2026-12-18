#include <doctest.h>

#include "lablog/lablog.hpp"

#include <exception>
#include <filesystem>
#include <fstream>
#include <type_traits>

namespace testsupport {
std::filesystem::path make_temp_dir();
void remove_dir(const std::filesystem::path& dir);
} // namespace testsupport

using lablog::corrupt_error;
using lablog::error;
using lablog::io_error;
using lablog::logger;
using lablog::unknown_version;

TEST_CASE("errors 19: недоступный каталог -> io_error") { // §6.1.19
    const auto base = testsupport::make_temp_dir();
    const auto regular_file = base / "regular";
    {
        std::ofstream out(regular_file);
        out << "x";
    }
    // Путь, у которого «родитель» — обычный файл, создать как каталог нельзя.
    bool threw = false;
    try {
        logger log(regular_file / "sub");
    } catch (const io_error&) {
        threw = true;
    }
    CHECK(threw);
    testsupport::remove_dir(base);
}

TEST_CASE("errors 20: все исключения наследуют lablog::error (C8)") { // §6.1.20
    static_assert(std::is_base_of_v<error, io_error>);
    static_assert(std::is_base_of_v<error, corrupt_error>);
    static_assert(std::is_base_of_v<corrupt_error, unknown_version>);
    static_assert(std::is_base_of_v<std::exception, error>);

    const auto base = testsupport::make_temp_dir();
    const auto regular_file = base / "regular";
    {
        std::ofstream out(regular_file);
        out << "x";
    }
    bool caught_as_std_exception = false;
    try {
        logger log(regular_file / "sub");
    } catch (const std::exception&) {
        caught_as_std_exception = true;
    }
    CHECK(caught_as_std_exception);
    testsupport::remove_dir(base);
}
