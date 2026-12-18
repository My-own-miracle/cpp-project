#pragma once

#include "jilog/node.hpp"

#include <cstddef>
#include <ostream>
#include <string>

namespace jilog {

// Запись дерева в канонической форме ЖИ-1.
//
// Вариант V = 10: A = 1 (форма чисел double), D = 1 (все кодовые точки >= U+007F
// экранируются как \uXXXX).
class writer {
public:
    struct options {
        bool pretty = false;
        std::size_t indent = 2;
        bool escape_non_ascii = true; // D = 1
    };

    writer() = default;
    explicit writer(options opts) : options_(opts) {}

    // Компактный режим не добавляет завершающий LF; отступный — добавляет ровно
    // один LF (см. §4.6).
    std::string dump(const node& value) const;

    const options& opts() const noexcept {
        return options_;
    }

private:
    options options_{};
};

// Компактный режим.
std::ostream& operator<<(std::ostream& os, const node& value);

} // namespace jilog
