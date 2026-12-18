#include <doctest.h>

#include "wavebench/wavebench.hpp"

#include <cmath>
#include <numbers>

namespace {

wavebench::config base_config() {
    wavebench::config cfg;
    cfg.grid_w = 8;
    cfg.grid_h = 8;
    cfg.rho = 0.5;
    cfg.initial = [](double, double) { return 0.0; };
    cfg.early_stop = false;
    cfg.snapshot_every = 0;
    return cfg;
}

template <typename Fn> void expect_config_error(Fn&& fn) {
    try {
        fn();
        FAIL("ожидалось config_error");
    } catch (const wavebench::config_error&) {
    }
}

} // namespace

TEST_CASE("config: CFL, размеры сетки, отсутствие initial") { // §6.1.1
    {
        auto cfg = base_config();
        cfg.rho = 0.8; // > 1/sqrt(2)
        expect_config_error([&] { wavebench::bench wall(cfg); });
    }
    {
        auto cfg = base_config();
        cfg.grid_w = 2;
        expect_config_error([&] { wavebench::bench wall(cfg); });
    }
    {
        auto cfg = base_config();
        cfg.grid_h = 0;
        expect_config_error([&] { wavebench::bench wall(cfg); });
    }
    {
        auto cfg = base_config();
        cfg.initial = nullptr;
        expect_config_error([&] { wavebench::bench wall(cfg); });
    }
}

TEST_CASE("config: граница CFL rho = 1/sqrt(2) принимается") { // §6.1.2
    auto cfg = base_config();
    cfg.rho = 1.0 / std::sqrt(2.0);
    auto build = [&] { wavebench::bench wall(cfg); };
    CHECK_NOTHROW(build());
}
