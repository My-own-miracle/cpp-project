#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>

namespace wavebench {

class error : public std::runtime_error {
public:
    explicit error(const std::string& what) : std::runtime_error(what) {}
    explicit error(const char* what) : std::runtime_error(what) {}
};

// Нарушение конфигурации (CFL, размеры сетки, отсутствие initial и т.п.).
class config_error : public error {
public:
    using error::error;
};

// Численная авария: NaN/Inf в области после шага.
class numerics_error : public error {
public:
    numerics_error(std::size_t region, std::size_t step, std::size_t index)
        : error("numerics: NaN/Inf in region " + std::to_string(region) + ", step " +
                std::to_string(step) + ", node " + std::to_string(index)),
          region_(region), step_(step), index_(index) {}

    std::size_t region() const noexcept {
        return region_;
    }
    std::size_t step() const noexcept {
        return step_;
    }
    std::size_t index() const noexcept {
        return index_;
    }

private:
    std::size_t region_;
    std::size_t step_;
    std::size_t index_;
};

} // namespace wavebench
