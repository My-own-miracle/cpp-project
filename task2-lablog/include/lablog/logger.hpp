#pragma once

#include "lablog/error.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace lablog {

// K = 0: метка и отсчёт — строки.
using label_t = std::string;
using value_t = std::string;

struct config {
    std::size_t ram_limit = 1024 * 1024; // лимит ОЗУ (используется вытеснением)
};

// Однопоточный регистратор измерений с энергонезависимым журналом.
class logger {
public:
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
