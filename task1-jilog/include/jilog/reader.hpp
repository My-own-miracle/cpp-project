#pragma once

#include "jilog/node.hpp"

#include <cstddef>
#include <istream>
#include <string_view>

namespace jilog {

// Чтение текста ЖИ-1 в дерево узлов.
//
// Вариант V = 10: A = 1 (числа как double), B = 2 (повтор ключа — ошибка),
// C = 0 (строгий синтаксис), E = 160 (глубина по умолчанию).
class reader {
public:
    struct options {
        std::size_t max_depth = 160;
    };

    reader() = default;
    explicit reader(options opts) : options_(opts) {}

    // Бросает syntax_error (с координатой) при дефекте текста.
    node parse(std::string_view text) const;
    node parse_stream(std::istream& in) const;

    const options& opts() const noexcept {
        return options_;
    }

private:
    options options_{};
};

} // namespace jilog
