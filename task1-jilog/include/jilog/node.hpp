#pragma once

#include "jilog/error.hpp"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace jilog {

// Узел дерева ЖИ-1. Шесть видов: пусто, флаг, число, строка, список, таблица.
//
// Таблица хранит ключи в порядке вставки (вектор строк) и отдельный индекс
// std::map<key, position> для поиска за O(log n); порядок обхода не зависит
// от индекса.
class node {
public:
    enum class kind { blank, flag, number, text, list, table };

    node() = default;

    static node make_blank();
    static node make_flag(bool value);
    static node make_number(double value);
    static node make_text(std::string value);
    static node make_list();
    static node make_table();

    kind get_kind() const noexcept {
        return kind_;
    }

    // Типизированный доступ; неверный вид -> type_error.
    bool as_flag() const;
    double as_number() const;
    const std::string& as_text() const;

    // Число элементов в списке/таблице; для остальных видов 0.
    std::size_t size() const noexcept;
    bool empty() const noexcept {
        return size() == 0;
    }

    // Доступ по индексу (список) и по ключу (таблица).
    // Неверный вид -> type_error; промах -> std::out_of_range.
    const node& operator[](std::size_t index) const;
    node& operator[](std::size_t index);
    const node& operator[](const std::string& key) const;
    node& operator[](const std::string& key);

    const std::string& key_at(std::size_t index) const;
    const node& value_at(std::size_t index) const;

    // Конструирование контейнеров.
    void push_back(node item);             // только для списка
    void set(std::string key, node value); // только для таблицы, уникальные ключи (B=2)

    node(const node&) = default;
    node& operator=(const node&) = default;
    node(node&& other) noexcept;
    node& operator=(node&& other) noexcept;
    ~node() = default;

    bool operator==(const node& other) const;
    bool operator!=(const node& other) const {
        return !(*this == other);
    }

private:
    void reset_to_blank() noexcept;
    void move_from(node& other) noexcept;

    kind kind_ = kind::blank;
    bool flag_ = false;
    double number_ = 0.0;
    std::string text_;
    std::vector<node> items_;
    std::vector<std::string> keys_;
    std::vector<node> values_;
    std::map<std::string, std::size_t> index_;
};

} // namespace jilog
