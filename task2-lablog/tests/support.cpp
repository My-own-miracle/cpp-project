#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

namespace testsupport {

std::filesystem::path make_temp_dir() {
    static std::atomic<unsigned> counter{0};
    const unsigned id = counter.fetch_add(1);
    const auto dir = std::filesystem::temp_directory_path() /
                     ("lablog_test_" + std::to_string(static_cast<long long>(::getpid())) + "_" +
                      std::to_string(id));
    std::filesystem::create_directories(dir);
    return dir;
}

void remove_dir(const std::filesystem::path& dir) {
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

std::vector<std::uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("cannot read " + path.string());
    }
    std::vector<std::uint8_t> bytes;
    char ch = 0;
    while (in.get(ch)) {
        bytes.push_back(static_cast<std::uint8_t>(static_cast<unsigned char>(ch)));
    }
    return bytes;
}

std::string to_hex(const std::vector<std::uint8_t>& bytes) {
    static const char* const digits = "0123456789ABCDEF";
    std::string out;
    out.reserve(bytes.size() * 3);
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i != 0) {
            out.push_back(' ');
        }
        const std::uint8_t byte = bytes[i];
        out.push_back(digits[byte >> 4]);
        out.push_back(digits[byte & 0x0FU]);
    }
    return out;
}

} // namespace testsupport
