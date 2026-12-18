// Независимая серийная реализация схемы «крест» для тестов (oracle, §5.2).
// Пишется отдельно от библиотеки, чтобы сравнивать с многопоточным прогоном.
#include <cmath>
#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

namespace {

double value_at(const std::vector<double>& field, std::size_t gw, std::size_t gh, std::ptrdiff_t i,
                std::ptrdiff_t j, int edge) {
    const auto gw_s = static_cast<std::ptrdiff_t>(gw);
    const auto gh_s = static_cast<std::ptrdiff_t>(gh);
    if (i >= 0 && i < gw_s && j >= 0 && j < gh_s) {
        return field[static_cast<std::size_t>(j) * gw + static_cast<std::size_t>(i)];
    }
    if (edge == 0) { // hard
        return 0.0;
    }
    if (edge == 1) { // reflective
        std::ptrdiff_t ci = i < 0 ? -i : i;
        std::ptrdiff_t cj = j < 0 ? -j : j;
        if (ci >= gw_s) {
            ci = 2 * (gw_s - 1) - ci;
        }
        if (cj >= gh_s) {
            cj = 2 * (gh_s - 1) - cj;
        }
        return field[static_cast<std::size_t>(cj) * gw + static_cast<std::size_t>(ci)];
    }
    std::ptrdiff_t ci = i % gw_s; // periodic
    std::ptrdiff_t cj = j % gh_s;
    if (ci < 0) {
        ci += gw_s;
    }
    if (cj < 0) {
        cj += gh_s;
    }
    return field[static_cast<std::size_t>(cj) * gw + static_cast<std::size_t>(ci)];
}

double step_node(const std::vector<double>& cur, const std::vector<double>& prev, std::size_t gw,
                 std::size_t gh, std::size_t i, std::size_t j, double rho2, double gamma_rho,
                 int edge) {
    const std::size_t index = j * gw + i;
    const double center = cur[index];
    if (edge == 0 && (i == 0 || i + 1 == gw || j == 0 || j + 1 == gh)) {
        return center;
    }
    const double older = prev[index];
    const auto ii = static_cast<std::ptrdiff_t>(i);
    const auto jj = static_cast<std::ptrdiff_t>(j);
    const double left = value_at(cur, gw, gh, ii - 1, jj, edge);
    const double right = value_at(cur, gw, gh, ii + 1, jj, edge);
    const double down = value_at(cur, gw, gh, ii, jj - 1, edge);
    const double up = value_at(cur, gw, gh, ii, jj + 1, edge);
    return 2.0 * center - older + rho2 * (left + right + down + up - 4.0 * center) -
           gamma_rho * (center - older);
}

} // namespace

std::vector<double> run_serial(std::size_t gw, std::size_t gh, double rho, double gamma, int edge,
                               const std::function<double(double, double)>& initial,
                               std::size_t steps) {
    const std::size_t cells = gw * gh;
    std::vector<double> cur(cells, 0.0);
    std::vector<double> prev(cells, 0.0);
    std::vector<double> next(cells, 0.0);

    for (std::size_t j = 0; j < gh; ++j) {
        for (std::size_t i = 0; i < gw; ++i) {
            const double x = edge == 2 ? static_cast<double>(i) / static_cast<double>(gw)
                                       : static_cast<double>(i) / static_cast<double>(gw - 1);
            const double y = edge == 2 ? static_cast<double>(j) / static_cast<double>(gh)
                                       : static_cast<double>(j) / static_cast<double>(gh - 1);
            const std::size_t index = j * gw + i;
            const double value = initial(x, y);
            cur[index] = value;
            prev[index] = value;
        }
    }

    const double rho2 = rho * rho;
    const double gamma_rho = gamma * rho;
    for (std::size_t n = 0; n < steps; ++n) {
        for (std::size_t j = 0; j < gh; ++j) {
            for (std::size_t i = 0; i < gw; ++i) {
                const std::size_t index = j * gw + i;
                next[index] = step_node(cur, prev, gw, gh, i, j, rho2, gamma_rho, edge);
            }
        }
        std::swap(cur, next);  // cur = u^{n+1}, next = u^n
        std::swap(prev, next); // prev = u^n, next = u^{n-1}
    }
    return cur;
}
