cmake_minimum_required(VERSION 3.16)
project(jilog LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Строгие предупреждения (кросс-компиляторные)
if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
endif()

# Санитайзеры (ASan + UBSan) — только для GCC/Clang
option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if(ENABLE_SANITIZERS AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# Библиотека
add_library(jilog STATIC
    src/node.cpp
    src/reader.cpp
    src/writer.cpp
)
target_include_directories(jilog PUBLIC include PRIVATE src)
target_compile_features(jilog PUBLIC cxx_std_20)

# Тесты (doctest — single-header в third_party/)
file(GLOB JILOG_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
add_executable(unit_tests ${JILOG_TEST_SOURCES})
target_link_libraries(unit_tests PRIVATE jilog)
target_include_directories(unit_tests PRIVATE third_party tests)

enable_testing()
add_test(NAME unit_tests COMMAND unit_tests)
