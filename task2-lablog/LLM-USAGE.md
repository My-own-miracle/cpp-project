# LLM-USAGE — task2 `lablog`

Журнал использования LLM при выполнении задания. Формат: дата, инструмент,
что запрашивалось, что вошло в код.

| Дата | Инструмент | Запрос | Вошло в код |
|---|---|---|---|
| 2026-12-06 | opencode (deepseek) | Разбор спецификации task2 и вычисление параметров варианта V=10 (K/S/M/F/T/C/R) | `README.md`, раздел «Мой вариант» |
| 2026-12-06 | opencode (deepseek) | Ручной расчёт КП-1/КП-2: байты payload, CRC32, полный hex-дамп журнала | `README.md`, раздел «Контрольные последовательности» |
| 2026-12-06 | opencode (deepseek) | CRC32, формат журнала R=1, восстановление с обрывом хвоста и повреждением | `src/crc32.*`, `src/journal.*`, `tests/crc_tests.cpp`, `tests/journal_tests.cpp` |
| 2026-12-06 | opencode (deepseek) | `logger`: память, порядок «журнал→память», tombstones, переоткрытие | `include/lablog/logger.hpp`, `src/logger.cpp`, `tests/logger_tests.cpp` |
| 2026-12-06 | opencode (deepseek) | Сводка/уплотнение (temp→fsync→rename), T=1, загрузка сводки | `src/logger.cpp`, `tests/summary_tests.cpp` |
| 2026-12-06 | opencode (deepseek) | FIFO-вытеснение, чтение вытесненных с диска | `src/logger.cpp`, `tests/eviction_tests.cpp` |
| 2026-12-06 | opencode (deepseek) | Итератор и диапазон `[from,to)`, семантика C5 | `include/lablog/logger.hpp`, `src/logger.cpp`, `tests/iterator_tests.cpp` |
| 2026-12-06 | opencode (deepseek) | Инъекция отказа, oracle-тест, тесты ошибок | `src/journal.cpp`, `src/logger.cpp`, `tests/crash_tests.cpp`, `tests/oracle_tests.cpp`, `tests/errors_tests.cpp` |
| 2026-12-06 | opencode (deepseek) | Использование из стороннего проекта: install/find_package, пример, публичный API | `CMakeLists.txt`, `cmake/lablogConfig.cmake.in`, `examples/lablog_demo.cpp`, `README.md` |

Замечание: значения CRC32 сверены с обязательными тест-векторами §4.5
(`""`, `"123456789"`, `"The quick brown fox ..."`). Эти же байты станут
тестами `control_seq_1`, `control_seq_2`.
