#include <doctest.h>

#include "crc32.hpp"

#include <string_view>

using lablog::detail::crc32;

TEST_CASE("crc32: обязательные тест-векторы §4.5") { // §6.1.7
    CHECK(crc32(std::string_view("")) == 0x00000000U);
    CHECK(crc32(std::string_view("123456789")) == 0xCBF43926U);
    CHECK(crc32(std::string_view("The quick brown fox jumps over the lazy dog")) == 0x414FA339U);
}
