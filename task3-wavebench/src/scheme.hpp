#pragma once

#include "wavebench/bench.hpp"

#include <cstddef>
#include <vector>

namespace wavebench::detail {

bool is_boundary(std::size_t i, std::size_t j, std::size_t gw, std::size_t gh);

// Значение поля с учётом краевого условия (фиктивные узлы).
double value_at(const std::vector<double>& field, std::size_t gw, std::size_t gh, std::ptrdiff_t i,
                std::ptrdiff_t j, edge_condition edges);

// Один узел схемы «крест» (u^{n+1}[i][j]).
double node_step(const std::vector<double>& cur, const std::vector<double>& prev, std::size_t gw,
                 std::size_t gh, std::size_t i, std::size_t j, double rho2, double gamma_rho,
                 edge_condition edges);

// Энергия E^n по u^n (un), u^{n+1} (unext), u^{n-1} (uprev); Δ = 1.
double energy(const std::vector<double>& un, const std::vector<double>& unext,
              const std::vector<double>& uprev, std::size_t gw, std::size_t gh, double rho,
              edge_condition edges);

} // namespace wavebench::detail
