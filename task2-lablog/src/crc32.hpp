#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace lablog::detail {

// CRC32: отражённый полином 0xEDB88320, init 0xFFFFFFFF, финальный XOR.
std::uint32_t crc32(std::span<const std::uint8_t> data);

inline std::uint32_t crc32(std::string_view text) {
    return crc32(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()),
                                               text.size()));
}

} // namespace lablog::detail
