#pragma once

#include "lablog/error.hpp"

#include <cstddef>
#include <filesystem>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace lablog {

// K = 0: метка и отсчёт — строки.
using label_t = std::string;
using value_t = std::string;

struct config {
    std::size_t ram_limit = 1024 * 1024; // лимит ОЗУ (FIFO-вытеснение)

    // Тестовая инъекция отказа (0 — выключено): при следующей мутации записать
    // не более fault_write_bytes байт журнала и бросить io_error.
    // fault_after_fsync=true моделирует «запись успела на диск» (fsync выполнен).
    std::size_t fault_write_bytes = 0;
    bool fault_after_fsync = false;
};

// Элемент перебора: ключ + текущее значение (nullopt, если метка стёрта).
struct record_view {
    label_t key;
    std::optional<value_t> value;
};

// Однопоточный регистратор измерений с энергонезависимым журналом.
class logger {
public:
    // Итератор фиксирует множество меток на момент создания (C5);
    // значения читаются на момент обращения. Обход — по возрастанию меток (C6).
    class iterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = record_view;
        using difference_type = std::ptrdiff_t;
        using pointer = const record_view*;
        using reference = record_view;

        iterator() = default;

        record_view operator*() const;
        iterator& operator++();
        iterator operator++(int);
        bool operator==(const iterator& other) const;
        bool operator!=(const iterator& other) const;

    private:
        friend class logger;
        iterator(const logger* owner, std::shared_ptr<const std::vector<label_t>> keys,
                 std::size_t position);
        bool at_end() const;

        const logger* owner_ = nullptr;
        std::shared_ptr<const std::vector<label_t>> keys_;
        std::size_t position_ = 0;
    };

    explicit logger(std::filesystem::path dir, config cfg = {});
    ~logger();

    logger(const logger&) = delete;
    logger& operator=(const logger&) = delete;
    logger(logger&&) = delete;
    logger& operator=(logger&&) = delete;

    // Сначала запись в журнал, затем применение в памяти (C1).
    // Возвращает прежний отсчёт, если метка была жива.
    std::optional<value_t> record(label_t label, value_t value);

    std::optional<value_t> read(const label_t& label) const;

    // Сначала tombstone в журнал, затем удаление из памяти (C2).
    std::optional<value_t> erase(const label_t& label);

    std::size_t size() const noexcept; // число живых меток
    std::size_t journal_size() const;  // байт в текущем журнале

    // Диагностика (в т.ч. для теста порядка вытеснения): значение сейчас в ОЗУ.
    bool is_resident(const label_t& label) const;

    iterator begin() const;
    iterator end() const;

    // S = 1: диапазонный просмотр [from, to) по метке (отсортированный).
    std::pair<iterator, iterator> range(const label_t& from, const label_t& to) const;

    // Полный снимок живого состояния в summary.bin (temp -> fsync -> rename),
    // затем журнал обрезается до заголовка.
    void summary();

    // Уплотнение: консистентный чекпоинт (сводка + обрезка журнала).
    void compact();

private:
    struct impl;
    std::unique_ptr<impl> impl_;
};

} // namespace lablog
