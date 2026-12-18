#include <doctest.h>

#include "wavebench/wavebench.hpp"

#include <cmath>
#include <numbers>

namespace {

wavebench::config control_config() {
    wavebench::config cfg;
    cfg.grid_w = 12;
    cfg.grid_h = 9;
    cfg.rho = 0.5;
    cfg.gamma = 0.15;
    cfg.edges = wavebench::edge_condition::reflective;
    cfg.initial = [](double x, double y) {
        return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
    };
    cfg.threads = 1;
    cfg.regions = 1;
    cfg.early_stop = false;
    cfg.snapshot_every = 0;
    return cfg;
}

} // namespace

TEST_CASE("control_run: КП §4.1 — два шага, узлы (5,4) и (0,4)") { // §6.1.9
    wavebench::bench wall(control_config());
    const std::size_t idx54 = 4 * 12 + 5;
    const std::size_t idx04 = 4 * 12 + 0;

    wall.run(1);
    CHECK(wall.steps_done() == 1);
    CHECK(std::fabs(wall.field()[idx54] - 0.093210124481) < 1e-9);
    CHECK(std::fabs(wall.field()[idx04] - 0.014086627842) < 1e-9);

    wall.run(1);
    CHECK(wall.steps_done() == 2);
    CHECK(std::fabs(wall.field()[idx54] - 0.082435574640) < 1e-9);
    CHECK(std::fabs(wall.field()[idx04] - 0.032802488118) < 1e-9);
}
