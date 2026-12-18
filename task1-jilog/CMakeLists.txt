cmake_minimum_required(VERSION 3.16)
project(jilog VERSION 1.0.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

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

option(JILOG_BUILD_TESTS "Build unit tests" ON)
option(JILOG_BUILD_EXAMPLES "Build examples" ON)

# Библиотека
add_library(jilog STATIC
    src/node.cpp
    src/reader.cpp
    src/writer.cpp
)
add_library(jilog::jilog ALIAS jilog)
target_include_directories(jilog
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE src
)
target_compile_features(jilog PUBLIC cxx_std_20)

# Тесты (doctest — single-header в third_party/)
if(JILOG_BUILD_TESTS)
    enable_testing()
    file(GLOB JILOG_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
    add_executable(unit_tests ${JILOG_TEST_SOURCES})
    target_link_libraries(unit_tests PRIVATE jilog::jilog)
    target_include_directories(unit_tests PRIVATE third_party)
    add_test(NAME unit_tests COMMAND unit_tests)
endif()

# Пример для стороннего пользователя
if(JILOG_BUILD_EXAMPLES)
    add_executable(jilog_demo examples/jilog_demo.cpp)
    target_link_libraries(jilog_demo PRIVATE jilog::jilog)
endif()

# Установка и экспорт для find_package(jilog CONFIG)
install(TARGETS jilog
    EXPORT jilogTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT jilogTargets
    NAMESPACE jilog::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/jilog
)

configure_package_config_file(
    cmake/jilogConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/jilogConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/jilog
)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/jilogConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/jilogConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/jilogConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/jilog
)
