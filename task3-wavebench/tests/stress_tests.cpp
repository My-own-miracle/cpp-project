#include <doctest.h>

#include "wavebench/wavebench.hpp"

#include <cmath>
#include <cstddef>
#include <numbers>

namespace {

double bumps(double x, double y) {
    return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
}

} // namespace

TEST_CASE("stress 17: 8 потоков, 512x512, 2000 шагов — конечно и без аварий") { // §6.1.17
    wavebench::config cfg;
    cfg.grid_w = 512;
    cfg.grid_h = 512;
    cfg.rho = 0.5;
    cfg.gamma = 0.15;
    cfg.edges = wavebench::edge_condition::reflective;
    cfg.initial = bumps;
    cfg.threads = 8;
    cfg.regions = 8;
    cfg.early_stop = false;
    cfg.snapshot_every = 0;

    wavebench::bench wall(cfg);
    wall.run(2000);

    CHECK(wall.steps_done() == 2000);
    CHECK(wall.stats().steps == 2000);
    CHECK(wall.stats().threads == 8);
    REQUIRE(wall.field().size() == 512U * 512U);
    bool finite = true;
    for (const double value : wall.field()) {
        finite = finite && std::isfinite(value);
    }
    CHECK(finite);
}
