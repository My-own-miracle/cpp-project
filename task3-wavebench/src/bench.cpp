#include "wavebench/bench.hpp"

#include "scheme.hpp"
#include "wavebench/frame.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <barrier>
#include <cmath>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace wavebench {
namespace {

void validate(const config& cfg) {
    if (!cfg.initial) {
        throw config_error("initial profile is not set");
    }
    if (cfg.grid_w < 3 || cfg.grid_h < 3) {
        throw config_error("grid_w and grid_h must be >= 3");
    }
    if (!std::isfinite(cfg.rho) || cfg.rho <= 0.0) {
        throw config_error("rho must be a positive finite number");
    }
    const double cfl = 1.0 / std::sqrt(2.0);
    if (cfg.rho > cfl + 1e-12) {
        throw config_error("CFL violated: rho > 1/sqrt(2)");
    }
    if (!std::isfinite(cfg.gamma) || cfg.gamma < 0.0) {
        throw config_error("gamma must be finite and >= 0");
    }
    if (cfg.decomp != decomposition::stripes) {
        throw config_error("only stripes (G=0) decomposition is implemented");
    }
    if (cfg.early_stop && !(cfg.epsilon_amp > 0.0)) {
        throw config_error("epsilon_amp must be > 0 when early_stop is enabled");
    }
}

std::size_t resolve_threads(const config& cfg) {
    if (cfg.threads != 0) {
        return cfg.threads;
    }
    unsigned hardware = std::thread::hardware_concurrency();
    if (hardware == 0) {
        hardware = 2;
    }
    std::size_t threads = hardware;
    if (threads < 2) {
        threads = 2;
    }
    if (threads > 16) {
        threads = 16;
    }
    return threads;
}

std::string frame_name(std::size_t step) {
    std::string digits = std::to_string(step);
    if (digits.size() < 4) {
        digits.insert(0, 4 - digits.size(), '0');
    }
    return "frame_" + digits + ".bin";
}

} // namespace

struct bench::impl {
    struct stripe {
        std::size_t begin;
        std::size_t end;
    };

    explicit impl(config cfg)
        : gw_(cfg.grid_w), gh_(cfg.grid_h), rho_(cfg.rho), rho2_(cfg.rho * cfg.rho),
          gamma_rho_(cfg.gamma * cfg.rho), edges_(cfg.edges), threads_(resolve_threads(cfg)),
          early_stop_(cfg.early_stop), epsilon_(cfg.epsilon_amp),
          snapshot_every_(cfg.snapshot_every), snapshot_dir_(cfg.snapshot_dir),
          collect_energy_(cfg.collect_energy), inject_nan_(cfg.inject_nan),
          inject_step_(cfg.inject_nan_step), inject_index_(cfg.inject_nan_index) {
        validate(cfg);

        const std::size_t cells = gw_ * gh_;
        for (auto& layer : layers_) {
            layer.assign(cells, 0.0);
        }
        fill_initial(cfg);

        std::size_t region_count = cfg.regions != 0 ? cfg.regions : threads_;
        if (region_count == 0) {
            region_count = 1;
        }
        if (region_count > gh_) {
            region_count = gh_;
        }
        regions_.reserve(region_count);
        const std::size_t base = gh_ / region_count;
        const std::size_t remainder = gh_ % region_count;
        std::size_t cursor = 0;
        for (std::size_t r = 0; r < region_count; ++r) {
            const std::size_t rows = base + (r < remainder ? 1 : 0);
            regions_.push_back(stripe{cursor, cursor + rows});
            cursor += rows;
        }

        sync_ = std::make_unique<std::barrier<>>(threads_ + 1);
    }

    void fill_initial(const config& cfg) {
        const bool periodic = edges_ == edge_condition::periodic;
        for (std::size_t j = 0; j < gh_; ++j) {
            for (std::size_t i = 0; i < gw_; ++i) {
                const double x = periodic ? static_cast<double>(i) / static_cast<double>(gw_)
                                          : static_cast<double>(i) / static_cast<double>(gw_ - 1);
                const double y = periodic ? static_cast<double>(j) / static_cast<double>(gh_)
                                          : static_cast<double>(j) / static_cast<double>(gh_ - 1);
                const std::size_t index = j * gw_ + i;
                const double value = cfg.initial(x, y);
                layers_[0][index] = value;
                layers_[1][index] = cfg.initial_prev ? cfg.initial_prev(x, y) : value;
            }
        }
    }

    void worker(std::size_t worker_index) {
        for (;;) {
            if (finished_.load(std::memory_order_acquire)) {
                break;
            }
            const std::vector<double>& cur = layers_[cur_index_];
            const std::vector<double>& prev = layers_[prev_index_];
            std::vector<double>& next = layers_[next_index_];
            const std::size_t step = current_step_.load(std::memory_order_relaxed);

            double local_max = 0.0;
            for (std::size_t r = worker_index; r < regions_.size(); r += threads_) {
                const stripe& region = regions_[r];
                for (std::size_t j = region.begin; j < region.end; ++j) {
                    for (std::size_t i = 0; i < gw_; ++i) {
                        const std::size_t index = j * gw_ + i;
                        double value =
                            detail::node_step(cur, prev, gw_, gh_, i, j, rho2_, gamma_rho_, edges_);
                        if (inject_nan_ && step == inject_step_ && index == inject_index_) {
                            value = std::numeric_limits<double>::quiet_NaN();
                        }
                        next[index] = value;

                        const double magnitude = std::fabs(value);
                        if (magnitude > local_max) {
                            local_max = magnitude;
                        }
                        if (!std::isfinite(value)) {
                            bool expected = false;
                            if (numerics_found_.compare_exchange_strong(expected, true)) {
                                num_region_.store(r, std::memory_order_relaxed);
                                num_index_.store(index, std::memory_order_relaxed);
                            }
                        }
                    }
                }
            }

            double observed = max_amplitude_.load(std::memory_order_relaxed);
            while (local_max > observed && !max_amplitude_.compare_exchange_weak(
                                               observed, local_max, std::memory_order_relaxed)) {
            }

            sync_->arrive_and_wait(); // шаг вычислен
            sync_->arrive_and_wait(); // решение управляющего потока
        }
    }

    void rotate() {
        const std::size_t old_prev = prev_index_;
        prev_index_ = cur_index_;
        cur_index_ = next_index_;
        next_index_ = old_prev;
    }

    double current_energy() const {
        return detail::energy(layers_[cur_index_], layers_[next_index_], layers_[prev_index_], gw_,
                              gh_, rho_, edges_);
    }

    void write_current_frame(std::size_t step) {
        std::error_code ec;
        std::filesystem::create_directories(snapshot_dir_, ec);
        if (ec) {
            throw error("snapshot: cannot create " + snapshot_dir_.string());
        }
        const auto path = snapshot_dir_ / frame_name(step);
        write_frame(path, static_cast<std::uint32_t>(gw_), static_cast<std::uint32_t>(gh_),
                    static_cast<std::uint32_t>(step), layers_[cur_index_]);
    }

    std::size_t gw_;
    std::size_t gh_;
    double rho_;
    double rho2_;
    double gamma_rho_;
    edge_condition edges_;
    std::size_t threads_;
    bool early_stop_;
    double epsilon_;
    std::size_t snapshot_every_;
    std::filesystem::path snapshot_dir_;
    bool collect_energy_;
    bool inject_nan_;
    std::size_t inject_step_;
    std::size_t inject_index_;

    std::vector<stripe> regions_;
    std::array<std::vector<double>, 3> layers_{};
    std::size_t cur_index_ = 0;
    std::size_t prev_index_ = 1;
    std::size_t next_index_ = 2;

    std::unique_ptr<std::barrier<>> sync_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stop_requested_{false};
    std::atomic<bool> finished_{false};
    std::atomic<bool> numerics_found_{false};
    std::atomic<std::size_t> num_region_{0};
    std::atomic<std::size_t> num_index_{0};
    std::atomic<double> max_amplitude_{0.0};
    std::atomic<std::size_t> current_step_{0};
    std::atomic<std::size_t> steps_done_{0};
    std::vector<double> energy_profile_;
};

bench::bench(config cfg) : impl_(std::make_unique<impl>(std::move(cfg))) {}

bench::~bench() = default;

void bench::run(std::size_t max_steps) {
    bool expected = false;
    if (!impl_->running_.compare_exchange_strong(expected, true)) {
        throw error("run() is already active");
    }
    struct running_guard {
        std::atomic<bool>& flag;
        ~running_guard() {
            flag.store(false);
        }
    } guard{impl_->running_};

    impl_->stop_requested_.store(false);
    impl_->finished_.store(false);
    impl_->energy_profile_.clear();
    impl_->max_amplitude_.store(0.0);
    impl_->numerics_found_.store(false);
    impl_->num_region_.store(0);
    impl_->num_index_.store(0);
    impl_->current_step_.store(impl_->steps_done_.load());

    if (max_steps == 0) {
        return;
    }

    std::vector<std::thread> workers;
    workers.reserve(impl_->threads_);
    for (std::size_t w = 0; w < impl_->threads_; ++w) {
        workers.emplace_back([this, w] { impl_->worker(w); });
    }

    std::exception_ptr failure;
    bool numerics = false;
    try {
        for (std::size_t local = 0; local < max_steps; ++local) {
            impl_->sync_->arrive_and_wait(); // A: области закончили шаг

            if (impl_->numerics_found_.load(std::memory_order_relaxed)) {
                numerics = true;
                break;
            }

            if (impl_->collect_energy_) {
                impl_->energy_profile_.push_back(impl_->current_energy());
            }

            const double amplitude = impl_->max_amplitude_.load(std::memory_order_relaxed);
            const bool stop_now = impl_->stop_requested_.load(std::memory_order_relaxed) ||
                                  (impl_->early_stop_ && amplitude < impl_->epsilon_);

            const std::size_t done = impl_->steps_done_.load() + 1;
            impl_->steps_done_.store(done);
            impl_->rotate();

            const bool last = (local + 1 >= max_steps) || stop_now;
            impl_->finished_.store(last, std::memory_order_release);

            if (impl_->snapshot_every_ > 0 && done % impl_->snapshot_every_ == 0) {
                impl_->write_current_frame(done);
            }

            if (!last) {
                impl_->max_amplitude_.store(0.0);
                impl_->numerics_found_.store(false);
                impl_->current_step_.store(done);
            }

            impl_->sync_->arrive_and_wait(); // B: можно начинать следующий шаг
            if (last) {
                break;
            }
        }

        if (numerics) {
            impl_->finished_.store(true, std::memory_order_release);
            impl_->sync_->arrive_and_wait(); // B: отпустить рабочие потоки
        }
    } catch (...) {
        failure = std::current_exception();
        impl_->finished_.store(true, std::memory_order_release);
        try {
            impl_->sync_->arrive_and_wait();
        } catch (...) {
        }
    }

    for (auto& thread : workers) {
        thread.join();
    }

    if (failure) {
        std::rethrow_exception(failure);
    }
    if (numerics) {
        throw numerics_error(impl_->num_region_.load(), impl_->steps_done_.load(),
                             impl_->num_index_.load());
    }
}

void bench::stop() {
    impl_->stop_requested_.store(true);
}

void bench::snapshot(const std::filesystem::path& file) const {
    if (impl_->running_.load()) {
        throw error("snapshot() is not available during run()");
    }
    write_frame(
        file, static_cast<std::uint32_t>(impl_->gw_), static_cast<std::uint32_t>(impl_->gh_),
        static_cast<std::uint32_t>(impl_->steps_done_.load()), impl_->layers_[impl_->cur_index_]);
}

const std::vector<double>& bench::field() const {
    if (impl_->running_.load()) {
        throw error("field() is not available during run()");
    }
    return impl_->layers_[impl_->cur_index_];
}

std::size_t bench::steps_done() const {
    return impl_->steps_done_.load();
}

bool bench::is_running() const {
    return impl_->running_.load();
}

bench::metrics bench::stats() const {
    metrics result;
    result.steps = impl_->steps_done_.load();
    result.threads = impl_->threads_;
    result.energy_profile = impl_->energy_profile_;
    return result;
}

} // namespace wavebench
