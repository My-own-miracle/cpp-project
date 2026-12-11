#include <atomic>
#include <cstddef>
#include <filesystem>
#include <string>
#include <unistd.h>

namespace testsupport {

std::filesystem::path make_temp_dir() {
    static std::atomic<unsigned> counter{0};
    const unsigned id = counter.fetch_add(1);
    const auto dir = std::filesystem::temp_directory_path() /
                     ("wavebench_test_" + std::to_string(static_cast<long long>(::getpid())) + "_" +
                      std::to_string(id));
    std::filesystem::create_directories(dir);
    return dir;
}

void remove_dir(const std::filesystem::path& dir) {
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

} // namespace testsupport
