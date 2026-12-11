#include "scheme.hpp"

#include <cmath>
#include <cstddef>

namespace wavebench::detail {

bool is_boundary(std::size_t i, std::size_t j, std::size_t gw, std::size_t gh) {
    return i == 0 || i + 1 == gw || j == 0 || j + 1 == gh;
}

double value_at(const std::vector<double>& field, std::size_t gw, std::size_t gh, std::ptrdiff_t i,
                std::ptrdiff_t j, edge_condition edges) {
    const auto gw_s = static_cast<std::ptrdiff_t>(gw);
    const auto gh_s = static_cast<std::ptrdiff_t>(gh);
    if (i >= 0 && i < gw_s && j >= 0 && j < gh_s) {
        return field[static_cast<std::size_t>(j) * gw + static_cast<std::size_t>(i)];
    }

    switch (edges) {
    case edge_condition::hard:
        return 0.0; // Дирихле: u = 0 за границей
    case edge_condition::reflective: {
        // Зеркальный фиктивный узел: u[-1] = u[1], u[gw] = u[gw-2].
        std::ptrdiff_t ci = i;
        std::ptrdiff_t cj = j;
        if (ci < 0) {
            ci = -ci;
        }
        if (ci >= gw_s) {
            ci = 2 * (gw_s - 1) - ci;
        }
        if (cj < 0) {
            cj = -cj;
        }
        if (cj >= gh_s) {
            cj = 2 * (gh_s - 1) - cj;
        }
        return field[static_cast<std::size_t>(cj) * gw + static_cast<std::size_t>(ci)];
    }
    case edge_condition::periodic: {
        std::ptrdiff_t ci = i % gw_s;
        std::ptrdiff_t cj = j % gh_s;
        if (ci < 0) {
            ci += gw_s;
        }
        if (cj < 0) {
            cj += gh_s;
        }
        return field[static_cast<std::size_t>(cj) * gw + static_cast<std::size_t>(ci)];
    }
    }
    return 0.0;
}

double node_step(const std::vector<double>& cur, const std::vector<double>& prev, std::size_t gw,
                 std::size_t gh, std::size_t i, std::size_t j, double rho2, double gamma_rho,
                 edge_condition edges) {
    const std::size_t index = j * gw + i;
    const double center = cur[index];

    // T = 0: крайние узлы не обновляются.
    if (edges == edge_condition::hard && is_boundary(i, j, gw, gh)) {
        return center;
    }

    const double older = prev[index];
    const auto ii = static_cast<std::ptrdiff_t>(i);
    const auto jj = static_cast<std::ptrdiff_t>(j);
    const double left = value_at(cur, gw, gh, ii - 1, jj, edges);
    const double right = value_at(cur, gw, gh, ii + 1, jj, edges);
    const double down = value_at(cur, gw, gh, ii, jj - 1, edges);
    const double up = value_at(cur, gw, gh, ii, jj + 1, edges);

    return 2.0 * center - older + rho2 * (left + right + down + up - 4.0 * center) -
           gamma_rho * (center - older);
}

double energy(const std::vector<double>& un, const std::vector<double>& unext,
              const std::vector<double>& uprev, std::size_t gw, std::size_t gh, double rho,
              edge_condition edges) {
    double total = 0.0;
    for (std::size_t j = 0; j < gh; ++j) {
        for (std::size_t i = 0; i < gw; ++i) {
            const std::size_t index = j * gw + i;
            const auto ii = static_cast<std::ptrdiff_t>(i);
            const auto jj = static_cast<std::ptrdiff_t>(j);
            const double left = value_at(un, gw, gh, ii - 1, jj, edges);
            const double right = value_at(un, gw, gh, ii + 1, jj, edges);
            const double down = value_at(un, gw, gh, ii, jj - 1, edges);
            const double up = value_at(un, gw, gh, ii, jj + 1, edges);
            const double dx = right - left;
            const double dy = up - down;
            const double velocity = (unext[index] - uprev[index]) / (2.0 * rho);
            total += 0.5 * velocity * velocity + 0.125 * (dx * dx + dy * dy);
        }
    }
    return total;
}

} // namespace wavebench::detail
