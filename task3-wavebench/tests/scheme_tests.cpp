#include <doctest.h>

#include "wavebench/wavebench.hpp"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <functional>
#include <numbers>
#include <vector>

// Независимый серийный oracle из tests/oracle.cpp (см. §5.2).
std::vector<double> run_serial(std::size_t gw, std::size_t gh, double rho, double gamma, int edge,
                               const std::function<double(double, double)>& initial,
                               std::size_t steps);

namespace {

double bumps(double x, double y) {
    return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
}

std::vector<double> oracle_for(std::size_t gw, std::size_t gh, double rho, double gamma, int edge,
                               std::size_t steps) {
    return run_serial(gw, gh, rho, gamma, edge, bumps, steps);
}

void require_same(const std::vector<double>& actual, const std::vector<double>& expected) {
    REQUIRE(actual.size() == expected.size());
    CHECK(std::memcmp(actual.data(), expected.data(), actual.size() * sizeof(double)) == 0);
}

wavebench::config base(std::size_t gw, std::size_t gh, double rho, double gamma,
                       wavebench::edge_condition edges) {
    wavebench::config cfg;
    cfg.grid_w = gw;
    cfg.grid_h = gh;
    cfg.rho = rho;
    cfg.gamma = gamma;
    cfg.edges = edges;
    cfg.initial = bumps;
    cfg.threads = 1;
    cfg.regions = 1;
    cfg.early_stop = false;
    cfg.snapshot_every = 0;
    return cfg;
}

} // namespace

TEST_CASE("scheme: T=0 (жёсткая заделка) — крайние узлы не меняются") { // §6.1.5
    constexpr std::size_t gw = 16;
    constexpr std::size_t gh = 16;
    auto cfg = base(gw, gh, 0.5, 0.15, wavebench::edge_condition::hard);
    wavebench::bench wall(cfg);
    wall.run(10);
    require_same(wall.field(), oracle_for(gw, gh, 0.5, 0.15, 0, 10));

    const auto& field = wall.field();
    for (std::size_t i = 0; i < gw; ++i) {
        CHECK(std::fabs(field[0 * gw + i]) < 1e-12);
        CHECK(std::fabs(field[(gh - 1) * gw + i]) < 1e-12);
    }
    for (std::size_t j = 0; j < gh; ++j) {
        CHECK(std::fabs(field[j * gw + 0]) < 1e-12);
        CHECK(std::fabs(field[j * gw + (gw - 1)]) < 1e-12);
    }
}

TEST_CASE("scheme: T=1 (отражающие) — симметрия и совпадение с oracle") { // §6.1.5, §6.1.7
    constexpr std::size_t gw = 17;
    constexpr std::size_t gh = 17;
    auto cfg = base(gw, gh, 0.5, 0.15, wavebench::edge_condition::reflective);
    cfg.threads = 2;
    cfg.regions = 3;
    wavebench::bench wall(cfg);
    wall.run(100);
    require_same(wall.field(), oracle_for(gw, gh, 0.5, 0.15, 1, 100));

    const auto& field = wall.field();
    for (std::size_t j = 0; j < gh; ++j) {
        for (std::size_t i = 0; i < gw; ++i) {
            const double value = field[j * gw + i];
            CHECK(std::fabs(value - field[j * gw + (gw - 1 - i)]) < 1e-12);
            CHECK(std::fabs(value - field[(gh - 1 - j) * gw + i]) < 1e-12);
        }
    }
}

TEST_CASE("scheme: T=2 (периодические) — заворот и совпадение с oracle") { // §6.1.5
    constexpr std::size_t gw = 16;
    constexpr std::size_t gh = 16;
    auto ramp = [](double x, double) { return x; };

    auto periodic_cfg = base(gw, gh, 0.5, 0.15, wavebench::edge_condition::periodic);
    periodic_cfg.initial = ramp;
    wavebench::bench periodic(periodic_cfg);
    periodic.run(1);

    auto reflective_cfg = base(gw, gh, 0.5, 0.15, wavebench::edge_condition::reflective);
    reflective_cfg.initial = ramp;
    wavebench::bench reflective(reflective_cfg);
    reflective.run(1);

    auto oracle_cfg = base(gw, gh, 0.5, 0.15, wavebench::edge_condition::periodic);
    oracle_cfg.initial = ramp;
    const auto expected = run_serial(gw, gh, 0.5, 0.15, 2, ramp, 1);
    require_same(periodic.field(), expected);

    // Периодический край «заворачивает» правое значение налево: левый узел
    // получает заметно больше, чем при отражении.
    CHECK(periodic.field()[4 * gw + 0] > reflective.field()[4 * gw + 0] + 0.1);
}

TEST_CASE("scheme: энергия при γ>0 не возрастает (допуск 1% E0)") { // §6.1.6
    constexpr std::size_t gw = 24;
    constexpr std::size_t gh = 24;
    // Малое rho: приближённая дискретная энергия из спеки имеет дрейф O(dt);
    // при rho=0.02 фактический максимум роста одного шага ~0.65% от E0.
    auto cfg = base(gw, gh, 0.02, 0.15, wavebench::edge_condition::reflective);
    cfg.threads = 2;
    cfg.regions = 2;
    cfg.collect_energy = true;
    wavebench::bench wall(cfg);
    wall.run(1000);

    const auto profile = wall.stats().energy_profile;
    REQUIRE(profile.size() == 1000);
    const double tolerance = 1e-2 * profile.front();
    for (std::size_t n = 1; n < profile.size(); ++n) {
        CHECK(profile[n] <= profile[n - 1] + tolerance);
    }
    CHECK(profile.back() < 0.5 * profile.front()); // диссипация заметна
}

TEST_CASE("convergence: T=1 аналог стоячей волны, второй порядок") {
    auto error_for = [](std::size_t n) {
        const double h = 1.0 / static_cast<double>(n - 1);
        const double rho = 0.2;
        const double target_time = 0.2;
        const auto steps = static_cast<std::size_t>(std::llround(target_time / (rho * h)));
        const double time = static_cast<double>(steps) * rho * h;
        const double omega = std::numbers::pi * std::numbers::sqrt2;

        auto wave = [](double x, double y) {
            return std::cos(std::numbers::pi * x) * std::cos(std::numbers::pi * y);
        };
        // Точный профиль на предыдущем слое: u(x,y,-dt) = u0 * cos(omega*dt).
        // Это даёт второй порядок (u^{-1}=u^0 — лишь O(dt) для нулевой скорости).
        const double previous_factor = std::cos(omega * rho * h);
        auto previous = [wave, previous_factor](double x, double y) {
            return wave(x, y) * previous_factor;
        };

        auto cfg = base(n, n, rho, 0.0, wavebench::edge_condition::reflective);
        cfg.initial = wave;
        cfg.initial_prev = previous;
        wavebench::bench wall(cfg);
        wall.run(steps);

        double error = 0.0;
        for (std::size_t j = 0; j < n; ++j) {
            for (std::size_t i = 0; i < n; ++i) {
                const double x = static_cast<double>(i) / static_cast<double>(n - 1);
                const double y = static_cast<double>(j) / static_cast<double>(n - 1);
                const double exact = wave(x, y) * std::cos(omega * time);
                const double diff = wall.field()[j * n + i] - exact;
                error += diff * diff;
            }
        }
        return std::sqrt(error / static_cast<double>(n * n));
    };

    const double coarse = error_for(32);
    const double fine = error_for(64);
    REQUIRE(fine > 0.0);
    const double ratio = coarse / fine;
    CHECK(ratio > 3.5);
    CHECK(ratio < 5.0);
}
