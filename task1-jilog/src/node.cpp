#include "jilog/node.hpp"

#include <utility>

namespace jilog {

node node::make_blank() {
    return node{};
}

node node::make_flag(bool value) {
    node result;
    result.kind_ = kind::flag;
    result.flag_ = value;
    return result;
}

node node::make_number(double value) {
    node result;
    result.kind_ = kind::number;
    result.number_ = value;
    return result;
}

node node::make_text(std::string value) {
    node result;
    result.kind_ = kind::text;
    result.text_ = std::move(value);
    return result;
}

node node::make_list() {
    node result;
    result.kind_ = kind::list;
    return result;
}

node node::make_table() {
    node result;
    result.kind_ = kind::table;
    return result;
}

bool node::as_flag() const {
    if (kind_ != kind::flag) {
        throw type_error("узел не является флагом");
    }
    return flag_;
}

double node::as_number() const {
    if (kind_ != kind::number) {
        throw type_error("узел не является числом");
    }
    return number_;
}

const std::string& node::as_text() const {
    if (kind_ != kind::text) {
        throw type_error("узел не является строкой");
    }
    return text_;
}

std::size_t node::size() const noexcept {
    if (kind_ == kind::list) {
        return items_.size();
    }
    if (kind_ == kind::table) {
        return keys_.size();
    }
    return 0;
}

const node& node::operator[](std::size_t index) const {
    if (kind_ != kind::list) {
        throw type_error("доступ по индексу применим только к списку");
    }
    if (index >= items_.size()) {
        throw std::out_of_range("индекс списка вне диапазона");
    }
    return items_[index];
}

node& node::operator[](std::size_t index) {
    if (kind_ != kind::list) {
        throw type_error("доступ по индексу применим только к списку");
    }
    if (index >= items_.size()) {
        throw std::out_of_range("индекс списка вне диапазона");
    }
    return items_[index];
}

const node& node::operator[](const std::string& key) const {
    if (kind_ != kind::table) {
        throw type_error("доступ по ключу применим только к таблице");
    }
    const auto it = index_.find(key);
    if (it == index_.end()) {
        throw std::out_of_range("ключ отсутствует в таблице: " + key);
    }
    return values_[it->second];
}

node& node::operator[](const std::string& key) {
    if (kind_ != kind::table) {
        throw type_error("доступ по ключу применим только к таблице");
    }
    const auto it = index_.find(key);
    if (it == index_.end()) {
        throw std::out_of_range("ключ отсутствует в таблице: " + key);
    }
    return values_[it->second];
}

const std::string& node::key_at(std::size_t index) const {
    if (kind_ != kind::table) {
        throw type_error("key_at применим только к таблице");
    }
    if (index >= keys_.size()) {
        throw std::out_of_range("индекс таблицы вне диапазона");
    }
    return keys_[index];
}

const node& node::value_at(std::size_t index) const {
    if (kind_ != kind::table) {
        throw type_error("value_at применим только к таблице");
    }
    if (index >= values_.size()) {
        throw std::out_of_range("индекс таблицы вне диапазона");
    }
    return values_[index];
}

void node::push_back(node item) {
    if (kind_ != kind::list) {
        throw type_error("push_back применим только к списку");
    }
    items_.push_back(std::move(item));
}

void node::set(std::string key, node value) {
    if (kind_ != kind::table) {
        throw type_error("set применим только к таблице");
    }
    if (index_.find(key) != index_.end()) {
        throw type_error("повтор ключа таблицы недопустим (B=2): " + key);
    }
    const std::size_t pos = keys_.size();
    index_.emplace(key, pos);
    keys_.push_back(std::move(key));
    values_.push_back(std::move(value));
}

void node::reset_to_blank() noexcept {
    kind_ = kind::blank;
    flag_ = false;
    number_ = 0.0;
    text_.clear();
    items_.clear();
    keys_.clear();
    values_.clear();
    index_.clear();
}

void node::move_from(node& other) noexcept {
    kind_ = other.kind_;
    flag_ = other.flag_;
    number_ = other.number_;
    text_ = std::move(other.text_);
    items_ = std::move(other.items_);
    keys_ = std::move(other.keys_);
    values_ = std::move(other.values_);
    index_ = std::move(other.index_);
    other.reset_to_blank();
}

node::node(node&& other) noexcept {
    move_from(other);
}

node& node::operator=(node&& other) noexcept {
    if (this != &other) {
        reset_to_blank();
        move_from(other);
    }
    return *this;
}

bool node::operator==(const node& other) const {
    if (kind_ != other.kind_) {
        return false;
    }
    switch (kind_) {
    case kind::blank:
        return true;
    case kind::flag:
        return flag_ == other.flag_;
    case kind::number:
        return number_ == other.number_;
    case kind::text:
        return text_ == other.text_;
    case kind::list:
        return items_ == other.items_;
    case kind::table:
        // Порядок вставки — часть значения: сравниваем последовательности.
        return keys_ == other.keys_ && values_ == other.values_;
    }
    return false;
}

} // namespace jilog
