cmake_minimum_required(VERSION 3.16)
project(lablog VERSION 1.0.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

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

option(LABLOG_BUILD_TESTS "Build unit tests" ON)
option(LABLOG_BUILD_EXAMPLES "Build examples" ON)

add_library(lablog STATIC
    src/crc32.cpp
    src/journal.cpp
    src/logger.cpp
)
add_library(lablog::lablog ALIAS lablog)
target_include_directories(lablog
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE src
)
target_compile_features(lablog PUBLIC cxx_std_20)

if(LABLOG_BUILD_TESTS)
    enable_testing()
    file(GLOB LABLOG_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
    add_executable(unit_tests ${LABLOG_TEST_SOURCES})
    target_link_libraries(unit_tests PRIVATE lablog::lablog)
    target_include_directories(unit_tests PRIVATE third_party src)
    add_test(NAME unit_tests COMMAND unit_tests)
endif()

if(LABLOG_BUILD_EXAMPLES)
    add_executable(lablog_demo examples/lablog_demo.cpp)
    target_link_libraries(lablog_demo PRIVATE lablog::lablog)
endif()

# Установка и экспорт для find_package(lablog CONFIG).
install(TARGETS lablog
    EXPORT lablogTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT lablogTargets
    NAMESPACE lablog::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/lablog
)

configure_package_config_file(
    cmake/lablogConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/lablogConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/lablog
)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/lablogConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/lablogConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/lablogConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/lablog
)
