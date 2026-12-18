#include <doctest.h>

#include "wavebench/wavebench.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <future>
#include <numbers>
#include <string>

namespace {

double bumps(double x, double y) {
    return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
}

} // namespace

TEST_CASE("numerics: инъекция NaN -> numerics_error, без дедлока") { // §6.1.12
    wavebench::config cfg;
    cfg.grid_w = 16;
    cfg.grid_h = 16;
    cfg.rho = 0.5;
    cfg.gamma = 0.15;
    cfg.edges = wavebench::edge_condition::reflective;
    cfg.initial = bumps;
    cfg.threads = 2;
    cfg.regions = 2;
    cfg.early_stop = false;
    cfg.snapshot_every = 0;
    cfg.inject_nan = true;
    cfg.inject_nan_step = 0;
    cfg.inject_nan_index = 5 * 16 + 5; // j=5 -> область 0

    wavebench::bench wall(cfg);
    auto task = std::async(std::launch::async, [&wall] { wall.run(10); });
    REQUIRE(task.wait_for(std::chrono::seconds(10)) == std::future_status::ready);

    try {
        task.get();
        FAIL("ожидалось numerics_error");
    } catch (const wavebench::numerics_error& error) {
        CHECK(error.region() == 0);
        CHECK(error.step() == 0);
        CHECK(error.index() == 5 * 16 + 5);
        CHECK(std::string(error.what()).find("NaN") != std::string::npos);
    }

    // Шаг с аварией не применён: кадр прежний и конечный.
    CHECK(wall.steps_done() == 0);
    REQUIRE(wall.field().size() == 16 * 16);
    for (const double value : wall.field()) {
        CHECK(std::isfinite(value));
    }
}
