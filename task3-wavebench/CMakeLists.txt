cmake_minimum_required(VERSION 3.16)
project(wavebench VERSION 1.0.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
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

option(WAVEBENCH_BUILD_TESTS "Build unit tests" ON)
option(WAVEBENCH_BUILD_EXAMPLES "Build examples" ON)

add_library(wavebench STATIC
    src/scheme.cpp
    src/frame.cpp
    src/bench.cpp
)
add_library(wavebench::wavebench ALIAS wavebench)
target_include_directories(wavebench
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE src
)
target_link_libraries(wavebench PUBLIC Threads::Threads)
target_compile_features(wavebench PUBLIC cxx_std_20)

if(WAVEBENCH_BUILD_TESTS)
    enable_testing()
    file(GLOB WAVEBENCH_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
    add_executable(unit_tests ${WAVEBENCH_TEST_SOURCES})
    target_link_libraries(unit_tests PRIVATE wavebench::wavebench)
    target_include_directories(unit_tests PRIVATE third_party src)
    add_test(NAME unit_tests COMMAND unit_tests)
endif()

if(WAVEBENCH_BUILD_EXAMPLES)
    add_executable(wavebench_demo examples/wavebench_demo.cpp)
    target_link_libraries(wavebench_demo PRIVATE wavebench::wavebench)
endif()

# Установка и экспорт для find_package(wavebench CONFIG).
install(TARGETS wavebench
    EXPORT wavebenchTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT wavebenchTargets
    NAMESPACE wavebench::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/wavebench
)

configure_package_config_file(
    cmake/wavebenchConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/wavebenchConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/wavebench
)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/wavebenchConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/wavebenchConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/wavebenchConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/wavebench
)
