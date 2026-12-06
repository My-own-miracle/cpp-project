# cpp-project

Курсовые задания по C++ (общий регламент — в `README.md` курса).

| Каталог | Задание | Ветка сдачи |
|---|---|---|
| `task1-jilog/` | `jilog` — чтение и запись журналов формата ЖИ-1 | `task1` |
| `task2-lablog/` | `lablog` — регистратор измерений с энергонезависимым журналом | `task2` |
| `task3-wavebench/` | `wavebench` — параллельный стенд колебаний мембраны | `task3` |

## Сборка и тесты (Linux / WSL)

Каждое задание — самостоятельный CMake-проект в своём каталоге:

```sh
cd task1-jilog
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

Сборка с санитайзерами:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON
```

Подробности по варианту и результатам контрольных примеров — в
`taskN-*/README.md` соответствующего задания.
