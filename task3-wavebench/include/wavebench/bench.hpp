#pragma once

#include "wavebench/error.hpp"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <vector>

namespace wavebench {

// T: края
enum class edge_condition { hard, reflective, periodic };

// G: декомпозиция (реализован вариант V=10 — горизонтальные полосы).
enum class decomposition { stripes };

using field_fn = std::function<double(double x, double y)>;

struct config {
    std::size_t grid_w = 256;
    std::size_t grid_h = 256;
    double rho = 0.5;      // параметр Куранта
    double gamma = 0.15;   // H=1 для V=10
    field_fn initial;      // u^0; x = i/(gw-1), y = j/(gh-1); для T=2 — i/gw, j/gh
    field_fn initial_prev; // u^{-1}; по умолчанию = initial

    edge_condition edges = edge_condition::reflective; // T=1
    decomposition decomp = decomposition::stripes;     // G=0
    std::size_t threads = 0; // W=1: 0 -> clamp(hardware_concurrency, 2, 16)
    std::size_t regions = 0; // 0 -> threads
    bool early_stop = true;  // S=1
    double epsilon_amp = 1e-6;
    std::size_t snapshot_every = 8; // K=8
    std::filesystem::path snapshot_dir = ".";
    bool collect_energy = false;

    // Тестовый хук: на шаге inject_nan_step записать NaN в узел inject_nan_index.
    bool inject_nan = false;
    std::size_t inject_nan_step = 0;
    std::size_t inject_nan_index = 0;
};

class bench {
public:
    struct metrics {
        std::size_t steps = 0;
        std::size_t threads = 0;
        std::vector<double> energy_profile;
    };

    explicit bench(config cfg);
    ~bench();

    bench(const bench&) = delete;
    bench& operator=(const bench&) = delete;
    bench(bench&&) = delete;
    bench& operator=(bench&&) = delete;

    // Блокирующий прогон до лимита/останова/аварии.
    void run(std::size_t max_steps);

    // Кнопка «стоп»: кооперативный останов из другого потока.
    void stop();

    // Текущий кадр в файл (только вне активного run()).
    void snapshot(const std::filesystem::path& file) const;

    const std::vector<double>& field() const;
    std::size_t steps_done() const;
    bool is_running() const;
    metrics stats() const;

private:
    struct impl;
    std::unique_ptr<impl> impl_;
};

} // namespace wavebench
