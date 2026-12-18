#include <doctest.h>

#include "wavebench/wavebench.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <functional>
#include <future>
#include <numbers>
#include <vector>

std::vector<double> run_serial(std::size_t gw, std::size_t gh, double rho, double gamma, int edge,
                               const std::function<double(double, double)>& initial,
                               std::size_t steps);

namespace {

double bumps(double x, double y) {
    return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
}

void require_same(const std::vector<double>& actual, const std::vector<double>& expected) {
    REQUIRE(actual.size() == expected.size());
    CHECK(std::memcmp(actual.data(), expected.data(), actual.size() * sizeof(double)) == 0);
}

wavebench::config base(std::size_t gw, std::size_t gh, std::size_t steps_unused = 0) {
    (void)steps_unused;
    wavebench::config cfg;
    cfg.grid_w = gw;
    cfg.grid_h = gh;
    cfg.rho = 0.5;
    cfg.gamma = 0.15;
    cfg.edges = wavebench::edge_condition::reflective;
    cfg.initial = bumps;
    cfg.early_stop = false;
    cfg.snapshot_every = 0;
    return cfg;
}

void run_with_timeout(wavebench::bench& wall, std::size_t steps) {
    auto task = std::async(std::launch::async, [&wall, steps] { wall.run(steps); });
    REQUIRE(task.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
    task.get();
}

} // namespace

TEST_CASE("parallel: бит-в-бит с серийным oracle (256x256, 200 шагов)") { // §6.1.4
    constexpr std::size_t gw = 256;
    constexpr std::size_t gh = 256;
    constexpr std::size_t steps = 200;
    const auto expected = run_serial(gw, gh, 0.5, 0.15, 1, bumps, steps);

    for (const std::size_t threads : {1U, 2U, 4U, 7U}) {
        auto cfg = base(gw, gh);
        cfg.threads = threads;
        cfg.regions = 0; // по умолчанию = threads
        wavebench::bench wall(cfg);
        wall.run(steps);
        CHECK(wall.steps_done() == steps);
        CHECK(wall.stats().steps == steps);
        CHECK(wall.stats().threads == threads);
        require_same(wall.field(), expected);
    }
}

TEST_CASE("C7: останов + повторный run = непрерывный прогон") { // §6.1.14
    constexpr std::size_t gw = 64;
    constexpr std::size_t gh = 64;
    auto cfg = base(gw, gh);
    cfg.threads = 2;
    cfg.regions = 2;

    wavebench::bench continuous(cfg);
    continuous.run(10);

    wavebench::bench split(cfg);
    split.run(3);
    split.run(7);

    CHECK(continuous.steps_done() == 10);
    CHECK(split.steps_done() == 10);
    require_same(split.field(), continuous.field());
}

TEST_CASE("C8: областей/потоков наоборот — без зависаний (таймаут)") { // §6.1.13
    constexpr std::size_t gw = 64;
    constexpr std::size_t gh = 64;
    constexpr std::size_t steps = 20;
    const auto expected = run_serial(gw, gh, 0.5, 0.15, 1, bumps, steps);

    for (const auto& shape :
         {std::pair<std::size_t, std::size_t>{4, 1}, std::pair<std::size_t, std::size_t>{2, 8}}) {
        auto cfg = base(gw, gh);
        cfg.threads = shape.first;
        cfg.regions = shape.second;
        wavebench::bench wall(cfg);
        run_with_timeout(wall, steps);
        CHECK(wall.steps_done() == steps);
        require_same(wall.field(), expected);
    }
}
