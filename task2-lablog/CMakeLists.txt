cmake_minimum_required(VERSION 3.16)
project(lablog VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
endif()

option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if(ENABLE_SANITIZERS AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

add_library(lablog STATIC
    src/crc32.cpp
    src/journal.cpp
    src/logger.cpp
)
target_include_directories(lablog PUBLIC include PRIVATE src)
target_compile_features(lablog PUBLIC cxx_std_20)

enable_testing()
file(GLOB LABLOG_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
add_executable(unit_tests ${LABLOG_TEST_SOURCES})
target_link_libraries(unit_tests PRIVATE lablog)
target_include_directories(unit_tests PRIVATE third_party src)

add_test(NAME unit_tests COMMAND unit_tests)
