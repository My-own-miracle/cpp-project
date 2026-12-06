cmake_minimum_required(VERSION 3.16)
project(jilog LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Строгие предупреждения (кросс-компиляторные)
if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
endif()

# Санитайзеры (ASan + UBSan) — только для GCC/Clang
option(ENABLE_SANITIZERS "Enable ASan and UBSan" OFF)
if(ENABLE_SANITIZERS AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# Библиотека (пока header-only)
add_library(jilog INTERFACE)
target_include_directories(jilog INTERFACE include)

# Тесты (doctest — single-header в third_party/)
add_executable(unit_tests tests/main.cpp)
target_link_libraries(unit_tests PRIVATE jilog)
target_include_directories(unit_tests PRIVATE third_party)

enable_testing()
add_test(NAME unit_tests COMMAND unit_tests)