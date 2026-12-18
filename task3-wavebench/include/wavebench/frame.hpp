#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace wavebench {

// Кадр WBCH: заголовок + grid_w*grid_h значений double (построчно).
struct frame {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t step = 0;
    std::vector<double> values;
};

// Формат: "WBCH" (4 байта), u32 версия = 1, u32 width, u32 height, u32 step,
// затем width*height значений double LE построчно.
void write_frame(const std::filesystem::path& file, std::uint32_t width, std::uint32_t height,
                 std::uint32_t step, const std::vector<double>& values);

// Неизвестная версия / битый файл -> error.
frame read_frame(const std::filesystem::path& file);

} // namespace wavebench
