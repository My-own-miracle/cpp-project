#include "wavebench/frame.hpp"

#include "wavebench/error.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace wavebench {
namespace {

void put_u32_le(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFFU));
}

std::uint32_t get_u32_le(const std::uint8_t* bytes) {
    return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8) |
           (static_cast<std::uint32_t>(bytes[2]) << 16) |
           (static_cast<std::uint32_t>(bytes[3]) << 24);
}

std::uint64_t byteswap64(std::uint64_t value) {
    return ((value & 0x00000000000000FFULL) << 56) | ((value & 0x000000000000FF00ULL) << 40) |
           ((value & 0x0000000000FF0000ULL) << 24) | ((value & 0x00000000FF000000ULL) << 8) |
           ((value & 0x000000FF00000000ULL) >> 8) | ((value & 0x0000FF0000000000ULL) >> 24) |
           ((value & 0x00FF000000000000ULL) >> 40) | ((value & 0xFF00000000000000ULL) >> 56);
}

void append_double_le(std::vector<std::uint8_t>& out, double value) {
    std::uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    if constexpr (std::endian::native == std::endian::big) {
        bits = byteswap64(bits);
    }
    for (int i = 0; i < 8; ++i) {
        out.push_back(static_cast<std::uint8_t>((bits >> (8 * i)) & 0xFFU));
    }
}

double read_double_le(const std::uint8_t* bytes) {
    std::uint64_t bits = 0;
    for (int i = 0; i < 8; ++i) {
        bits |= static_cast<std::uint64_t>(bytes[i]) << (8 * i);
    }
    if constexpr (std::endian::native == std::endian::big) {
        bits = byteswap64(bits);
    }
    double value = 0.0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

} // namespace

void write_frame(const std::filesystem::path& file, std::uint32_t width, std::uint32_t height,
                 std::uint32_t step, const std::vector<double>& values) {
    if (static_cast<std::size_t>(width) * static_cast<std::size_t>(height) != values.size()) {
        throw error("frame: size mismatch for " + file.string());
    }

    std::vector<std::uint8_t> bytes;
    bytes.reserve(20 + values.size() * 8);
    bytes.push_back('W');
    bytes.push_back('B');
    bytes.push_back('C');
    bytes.push_back('H');
    put_u32_le(bytes, 1); // версия
    put_u32_le(bytes, width);
    put_u32_le(bytes, height);
    put_u32_le(bytes, step);
    for (const double value : values) {
        append_double_le(bytes, value);
    }

    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw error("frame: cannot open " + file.string() + " for writing");
    }
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    if (!out) {
        throw error("frame: write failed " + file.string());
    }
}

frame read_frame(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        throw error("frame: cannot open " + file.string());
    }
    std::vector<std::uint8_t> bytes;
    char ch = 0;
    while (in.get(ch)) {
        bytes.push_back(static_cast<std::uint8_t>(static_cast<unsigned char>(ch)));
    }
    if (bytes.size() < 20) {
        throw error("frame: header truncated " + file.string());
    }

    if (bytes[0] != 'W' || bytes[1] != 'B' || bytes[2] != 'C' || bytes[3] != 'H') {
        throw error("frame: bad magic " + file.string());
    }
    const std::uint32_t version = get_u32_le(bytes.data() + 4);
    if (version != 1) {
        throw error("frame: unknown version " + std::to_string(version));
    }
    frame result;
    result.width = get_u32_le(bytes.data() + 8);
    result.height = get_u32_le(bytes.data() + 12);
    result.step = get_u32_le(bytes.data() + 16);

    const std::size_t count =
        static_cast<std::size_t>(result.width) * static_cast<std::size_t>(result.height);
    const std::size_t expected = 20 + count * 8;
    if (bytes.size() != expected) {
        throw error("frame: bad payload size " + file.string());
    }
    result.values.resize(count);
    const std::uint8_t* payload = bytes.data() + 20;
    for (std::size_t i = 0; i < count; ++i) {
        result.values[i] = read_double_le(payload + i * 8);
    }
    return result;
}

} // namespace wavebench
