#include <doctest.h>

#include "wavebench/wavebench.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <vector>

namespace testsupport {
std::filesystem::path make_temp_dir();
void remove_dir(const std::filesystem::path& dir);
} // namespace testsupport

namespace {

double bumps(double x, double y) {
    return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
}

wavebench::config base(const std::filesystem::path& dir) {
    wavebench::config cfg;
    cfg.grid_w = 10;
    cfg.grid_h = 7;
    cfg.rho = 0.5;
    cfg.gamma = 0.1;
    cfg.edges = wavebench::edge_condition::reflective;
    cfg.initial = bumps;
    cfg.threads = 2;
    cfg.regions = 2;
    cfg.early_stop = false;
    cfg.snapshot_every = 2;
    cfg.snapshot_dir = dir;
    return cfg;
}

void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFFU));
}

bool same_values(const std::vector<double>& a, const std::vector<double>& b) {
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(double)) == 0;
}

} // namespace

TEST_CASE("snapshot 15: частота K, раунд-трип, unknown version") { // §6.1.15, §6.3
    const auto dir = testsupport::make_temp_dir();
    wavebench::bench wall(base(dir));
    wall.run(6);

    CHECK(std::filesystem::exists(dir / "frame_0002.bin"));
    CHECK(std::filesystem::exists(dir / "frame_0004.bin"));
    CHECK(std::filesystem::exists(dir / "frame_0006.bin"));
    CHECK_FALSE(std::filesystem::exists(dir / "frame_0001.bin"));
    CHECK_FALSE(std::filesystem::exists(dir / "frame_0003.bin"));

    const auto last = wavebench::read_frame(dir / "frame_0006.bin");
    CHECK(last.width == 10);
    CHECK(last.height == 7);
    CHECK(last.step == 6);
    CHECK(same_values(last.values, wall.field()));

    // Явный снимок текущего кадра.
    wall.snapshot(dir / "explicit.bin");
    const auto explicit_frame = wavebench::read_frame(dir / "explicit.bin");
    CHECK(explicit_frame.step == 6);
    CHECK(same_values(explicit_frame.values, wall.field()));

    // Раунд-трип записи/чтения.
    wavebench::write_frame(dir / "roundtrip.bin", 10, 7, 3, wall.field());
    const auto roundtrip = wavebench::read_frame(dir / "roundtrip.bin");
    CHECK(roundtrip.step == 3);
    CHECK(same_values(roundtrip.values, wall.field()));

    // Неизвестная версия -> error.
    std::vector<std::uint8_t> bad = {'W', 'B', 'C', 'H'};
    put_u32(bad, 2);
    put_u32(bad, 10);
    put_u32(bad, 7);
    put_u32(bad, 1);
    {
        std::ofstream out(dir / "bad_version.bin", std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bad.data()),
                  static_cast<std::streamsize>(bad.size()));
    }
    CHECK_THROWS_AS(wavebench::read_frame(dir / "bad_version.bin"), wavebench::error);

    testsupport::remove_dir(dir);
}

TEST_CASE("snapshot: частота по умолчанию K=8") {
    const auto dir = testsupport::make_temp_dir();
    auto cfg = base(dir);
    cfg.snapshot_every = 8;
    wavebench::bench wall(cfg);
    wall.run(8);
    CHECK(std::filesystem::exists(dir / "frame_0008.bin"));
    testsupport::remove_dir(dir);
}
