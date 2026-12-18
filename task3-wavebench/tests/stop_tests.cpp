#include <doctest.h>

#include "wavebench/wavebench.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <future>
#include <numbers>
#include <thread>
#include <vector>

namespace testsupport {
std::filesystem::path make_temp_dir();
void remove_dir(const std::filesystem::path& dir);
} // namespace testsupport

namespace {

double bumps(double x, double y) {
    return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
}

wavebench::config base(std::size_t gw, std::size_t gh) {
    wavebench::config cfg;
    cfg.grid_w = gw;
    cfg.grid_h = gh;
    cfg.rho = 0.5;
    cfg.gamma = 0.15;
    cfg.edges = wavebench::edge_condition::reflective;
    cfg.initial = bumps;
    cfg.threads = 2;
    cfg.regions = 2;
    cfg.early_stop = false;
    cfg.snapshot_every = 0;
    return cfg;
}

} // namespace

TEST_CASE("S=1: ранний останов по амплитуде") { // §6.1.10
    auto cfg = base(32, 32);
    cfg.initial = [](double x, double y) {
        return 0.01 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
    };
    cfg.epsilon_amp = 0.2;
    cfg.early_stop = true;

    wavebench::bench wall(cfg);
    wall.run(1000);
    CHECK(wall.steps_done() == 1); // амплитуда ниже порога уже после 1-го шага
    CHECK(wall.stats().steps == 1);
}

TEST_CASE("stop(): кооперативный останов из другого потока; C6 во время run()") { // §6.1.11
    const auto dir = testsupport::make_temp_dir();
    auto cfg = base(256, 256);
    wavebench::bench wall(cfg);

    std::promise<void> done;
    auto finished = done.get_future();
    std::thread runner([&] {
        wall.run(100000000);
        done.set_value();
    });

    while (!wall.is_running()) {
        std::this_thread::yield();
    }

    // C6: field()/snapshot() недоступны во время активного run().
    CHECK_THROWS_AS(wall.field(), wavebench::error);
    CHECK_THROWS_AS(wall.snapshot(dir / "during.bin"), wavebench::error);

    while (wall.steps_done() == 0) {
        std::this_thread::yield();
    }
    wall.stop();

    REQUIRE(finished.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
    finished.get();
    runner.join();

    CHECK(wall.steps_done() >= 1);
    CHECK(wall.steps_done() < 100000000);
    REQUIRE(wall.field().size() == 256 * 256);
    bool finite = true;
    for (const double value : wall.field()) {
        finite = finite && std::isfinite(value);
    }
    CHECK(finite);
    testsupport::remove_dir(dir);
}
