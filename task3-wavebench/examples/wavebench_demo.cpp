// Пример использования wavebench как сторонней библиотеки:
//   wavebench_demo [frame_file]
// Запускает небольшой прогон, печатает число шагов и сохраняет/читает кадр.
#include "wavebench/wavebench.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <numbers>
#include <string>

int main(int argc, char** argv) {
    try {
        wavebench::config cfg;
        cfg.grid_w = 64;
        cfg.grid_h = 64;
        cfg.rho = 0.5;
        cfg.gamma = 0.1;
        cfg.edges = wavebench::edge_condition::reflective;
        cfg.initial = [](double x, double y) {
            return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
        };
        cfg.early_stop = false;
        cfg.snapshot_every = 0;

        wavebench::bench wall(cfg);
        wall.run(100);
        std::cout << "steps = " << wall.steps_done() << ", threads = " << wall.stats().threads
                  << '\n';

        const std::filesystem::path output =
            argc > 1 ? std::filesystem::path(argv[1])
                     : std::filesystem::temp_directory_path() / "wavebench_demo.bin";
        wall.snapshot(output);

        const wavebench::frame f = wavebench::read_frame(output);
        std::cout << "frame " << f.width << "x" << f.height << ", step " << f.step << ", values "
                  << f.values.size() << '\n';
        return 0;
    } catch (const wavebench::error& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
