# LLM-USAGE — task3 `wavebench`

Журнал использования LLM при выполнении задания. Формат: дата, инструмент,
что запрашивалось, что вошло в код.

| Дата | Инструмент | Запрос | Вошло в код |
|---|---|---|---|
| 2026-12-06 | opencode (deepseek) | Разбор спецификации task3 и вычисление параметров варианта V=10 (T/H/G/W/S/K) | `README.md`, раздел «Мой вариант» |
| 2026-12-06 | opencode (deepseek) | Ручной расчёт КП §4.1: два шага схемы «крест» для узлов (5,4) и (0,4) при T=1, γ=0.15 | `README.md`, раздел «Контрольный прогон» |
| 2026-12-06 | opencode (deepseek) | Ядро: схема «крест», края T=0/1/2, энергия, кадры WBCH | `src/scheme.*`, `src/frame.*`, `include/wavebench/*` |
| 2026-12-06 | opencode (deepseek) | Параллельный bench: G=0, два барьера, редукция максимума, stop/NaN/снимки | `src/bench.cpp` |
| 2026-12-06 | opencode (deepseek) | Тесты: КП, края, энергия/симметрия/сходимость, бит-в-бит, stop, NaN, снимки, стресс | `tests/*` |
| 2026-12-06 | opencode (deepseek) | CI: task3 в матрице gcc/clang и отдельный TSAN-job | `.github/workflows/ci.yml` |
| 2026-12-06 | opencode (deepseek) | Сторонний пользователь: install/find_package, пример, публичный API | `CMakeLists.txt`, `cmake/wavebenchConfig.cmake.in`, `examples/wavebench_demo.cpp`, `README.md` |

Замечание: значения КП вычислены по формулам схемы (калькулятор), с проверкой
двойным пересчётом; реализация лишь сверяется с ними тестом.
