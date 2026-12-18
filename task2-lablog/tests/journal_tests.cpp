#include <doctest.h>

#include "journal.hpp"
#include "lablog/error.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace testsupport {
std::filesystem::path make_temp_dir();
void remove_dir(const std::filesystem::path& dir);
std::vector<std::uint8_t> read_file(const std::filesystem::path& path);
std::string to_hex(const std::vector<std::uint8_t>& bytes);
} // namespace testsupport

namespace {

using lablog::detail::journal_file;

void write_file(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw std::runtime_error("cannot write " + path.string());
    }
    if (!bytes.empty()) {
        out.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
    }
    if (!out) {
        throw std::runtime_error("write failed " + path.string());
    }
}

const char* const kKp1 = "4C 41 42 4C 01 00 00 00 00 00 00 00 00 00 00 00 "
                         "0D 00 00 00 01 02 00 00 00 74 31 02 00 00 00 34 32 68 33 E2 26";

const char* const kKp2 = "4C 41 42 4C 01 00 00 00 00 00 00 00 00 00 00 00 "
                         "0D 00 00 00 01 02 00 00 00 74 31 02 00 00 00 34 32 68 33 E2 26 "
                         "07 00 00 00 02 02 00 00 00 74 31 94 D3 B6 5D";

} // namespace

TEST_CASE("control_seq_1: record(\"t1\", \"42\") — точные байты журнала") { // §6.1.9
    const auto dir = testsupport::make_temp_dir();
    const auto path = dir / "journal.bin";
    {
        journal_file journal(path);
        journal.append_record("t1", "42");
        journal.fsync_now();
    }
    CHECK(testsupport::to_hex(testsupport::read_file(path)) == kKp1);
    testsupport::remove_dir(dir);
}

TEST_CASE("control_seq_2: record + erase(\"t1\") — точные байты и tombstone") { // §6.1.9
    const auto dir = testsupport::make_temp_dir();
    const auto path = dir / "journal.bin";
    {
        journal_file journal(path);
        journal.append_record("t1", "42");
        journal.append_erase("t1");
        journal.fsync_now();
    }
    CHECK(testsupport::to_hex(testsupport::read_file(path)) == kKp2);
    {
        journal_file journal(path);
        REQUIRE(journal.entries().size() == 2);
        CHECK(journal.entries()[0].op == lablog::detail::op_code::record);
        CHECK(journal.entries()[1].op == lablog::detail::op_code::erase);
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("recovery 10: пустой файл журнала открывается и получает заголовок") { // §6.1.10
    const auto dir = testsupport::make_temp_dir();
    const auto path = dir / "journal.bin";
    write_file(path, {});
    {
        journal_file journal(path);
        CHECK(journal.size() == 16);
        CHECK(journal.entries().empty());
    }
    CHECK(testsupport::to_hex(testsupport::read_file(path)) ==
          "4C 41 42 4C 01 00 00 00 00 00 00 00 00 00 00 00");
    testsupport::remove_dir(dir);
}

TEST_CASE("recovery 11: обрыв хвоста — состояние до обрыва") { // §6.1.11
    const auto dir = testsupport::make_temp_dir();
    const auto path = dir / "journal.bin";
    {
        journal_file journal(path);
        journal.append_record("a", "1");
        journal.append_record("b", "2");
        journal.append_record("c", "3");
        journal.fsync_now();
    }
    const auto original = testsupport::read_file(path);
    REQUIRE(original.size() == 73); // 16 + 3 * 19

    struct cut_case {
        std::size_t cut;
        std::size_t expected_entries;
        std::size_t expected_size;
    };
    const cut_case cases[] = {
        {1, 2, 16 + 19 * 2}, // не хватает 1 байта CRC последней записи
        {9, 2, 16 + 19 * 2}, // половина последней записи (19/2)
        {20, 1, 16 + 19},    // вся последняя запись + 1 байт предыдущей
    };
    for (const auto& item : cases) {
        auto truncated = original;
        truncated.resize(original.size() - item.cut);
        write_file(path, truncated);
        journal_file journal(path);
        CHECK(journal.entries().size() == item.expected_entries);
        CHECK(journal.size() == item.expected_size);
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("recovery 12: битый payload — запись и всё после отбрасываются") { // §6.1.12
    const auto dir = testsupport::make_temp_dir();
    const auto path = dir / "journal.bin";
    {
        journal_file journal(path);
        journal.append_record("a", "1");
        journal.append_record("b", "2");
        journal.append_record("c", "3");
        journal.fsync_now();
    }
    const auto original = testsupport::read_file(path);

    // Бит в payload второй записи (offset 41) -> остаётся только первая.
    auto corrupted_second = original;
    corrupted_second[41] ^= 0xFFU;
    write_file(path, corrupted_second);
    {
        journal_file journal(path);
        CHECK(journal.entries().size() == 1);
        CHECK(journal.size() == 16 + 19);
    }

    // Бит в payload первой записи (offset 22) -> не остаётся ничего.
    auto corrupted_first = original;
    corrupted_first[22] ^= 0xFFU;
    write_file(path, corrupted_first);
    {
        journal_file journal(path);
        CHECK(journal.entries().empty());
        CHECK(journal.size() == 16);
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("recovery: неизвестная версия и плохая магия") { // §6.1.8
    const auto dir = testsupport::make_temp_dir();
    const auto path = dir / "journal.bin";

    write_file(path, {'L', 'A', 'B', 'L', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    try {
        journal_file journal(path);
        FAIL("ожидалось unknown_version");
    } catch (const lablog::unknown_version& error) {
        CHECK(error.version() == 2);
        CHECK(error.offset() == 4);
    }

    write_file(path, {'X', 'X', 'X', 'X', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    CHECK_THROWS_AS(static_cast<void>(journal_file(path)), lablog::corrupt_error);

    testsupport::remove_dir(dir);
}

TEST_CASE("recovery 13: случайный мусор — не падение, только error или успех") { // §6.1.13
    const auto dir = testsupport::make_temp_dir();
    const auto path = dir / "journal.bin";
    for (unsigned seed = 0; seed < 100; ++seed) {
        std::mt19937 generator(seed);
        std::vector<std::uint8_t> bytes(100);
        for (auto& byte : bytes) {
            byte = static_cast<std::uint8_t>(generator() % 256U);
        }
        write_file(path, bytes);
        try {
            journal_file journal(path);
            (void)journal;
        } catch (const lablog::error&) {
            // допустимо
        }
    }
    testsupport::remove_dir(dir);
}

TEST_CASE("errors: иерархия наследования (C8)") {
    static_assert(std::is_base_of_v<lablog::error, lablog::io_error>);
    static_assert(std::is_base_of_v<lablog::error, lablog::corrupt_error>);
    static_assert(std::is_base_of_v<lablog::corrupt_error, lablog::unknown_version>);
    static_assert(std::is_base_of_v<std::exception, lablog::error>);
}
