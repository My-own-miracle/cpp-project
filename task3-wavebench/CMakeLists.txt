cmake_minimum_required(VERSION 3.16)
project(wavebench VERSION 1.0.0 LANGUAGES CXX)

find_package(Threads REQUIRED)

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

option(ENABLE_TSAN "Enable ThreadSanitizer" OFF)
if(ENABLE_TSAN AND NOT MSVC)
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=thread)
endif()

add_library(wavebench STATIC
    src/scheme.cpp
    src/frame.cpp
    src/bench.cpp
)
target_include_directories(wavebench PUBLIC include PRIVATE src)
target_link_libraries(wavebench PUBLIC Threads::Threads)
target_compile_features(wavebench PUBLIC cxx_std_20)

enable_testing()
file(GLOB WAVEBENCH_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
add_executable(unit_tests ${WAVEBENCH_TEST_SOURCES})
target_link_libraries(unit_tests PRIVATE wavebench)
target_include_directories(unit_tests PRIVATE third_party src)
add_test(NAME unit_tests COMMAND unit_tests)
