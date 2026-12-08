cmake_minimum_required(VERSION 3.16)
project(Elevate VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

option(ELEVATE_BUILD_UI "Build the curses user interface when a curses library is available" ON)
option(ELEVATE_FETCH_PDCURSES "Windows: download PDCurses 3.9 (public domain) at configure time" ON)
option(ELEVATE_WERROR "Treat compiler warnings as errors" OFF)
set(ELEVATE_SANITIZE "" CACHE STRING "Sanitizers, e.g. address or address,undefined")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Flags for our own targets only (never for third party code).
add_library(elevate_options INTERFACE)
if(MSVC)
    target_compile_options(elevate_options INTERFACE /W4 /permissive- /utf-8)
    if(ELEVATE_WERROR)
        target_compile_options(elevate_options INTERFACE /WX)
    endif()
    if(ELEVATE_SANITIZE)
        target_compile_options(elevate_options INTERFACE /fsanitize=${ELEVATE_SANITIZE} /Zi)
        target_link_options(elevate_options INTERFACE /INCREMENTAL:NO)
    endif()
else()
    target_compile_options(elevate_options INTERFACE -Wall -Wextra -Wpedantic -Wshadow)
    if(ELEVATE_WERROR)
        target_compile_options(elevate_options INTERFACE -Werror)
    endif()
    if(ELEVATE_SANITIZE)
        target_compile_options(elevate_options INTERFACE
            -fsanitize=${ELEVATE_SANITIZE} -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
        target_link_options(elevate_options INTERFACE -fsanitize=${ELEVATE_SANITIZE})
    endif()
endif()

find_package(Threads REQUIRED)

# Core library: no terminal dependency.
add_library(elevate_core STATIC
    src/core/types.cpp
    src/core/config.cpp
    src/analytics/statistics.cpp
    src/analytics/metrics.cpp
    src/simulation/simulation.cpp
    src/simulation/interventions.cpp
    src/simulation/invariants.cpp
    src/simulation/persistence.cpp
    src/dispatcher/strategy.cpp
    src/dispatcher/controller.cpp
    src/algorithms/factory.cpp
    src/algorithms/teacher.cpp
    src/algorithms/classic_schedulers.cpp
    src/algorithms/cost_based.cpp
    src/analytics/benchmark.cpp
    src/analytics/export.cpp
    src/optimization/optimizer.cpp
)
target_include_directories(elevate_core PUBLIC include)
target_link_libraries(elevate_core PUBLIC Threads::Threads PRIVATE elevate_options)

# Screens and key handling: no curses dependency, therefore testable anywhere.
add_library(elevate_screens STATIC
    src/ui/canvas.cpp
    src/ui/renderer.cpp
    src/ui/session.cpp
)
target_link_libraries(elevate_screens PUBLIC elevate_core PRIVATE elevate_options)

# Commit recorded in benchmark output (as of the last CMake configure).
set(ELEVATE_GIT_COMMIT "unknown")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} describe --always --dirty --exclude=*
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        OUTPUT_VARIABLE _commit OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _git_result ERROR_QUIET)
    if(_git_result EQUAL 0)
        set(ELEVATE_GIT_COMMIT "${_commit}")
    endif()
endif()

add_executable(elevate_cli src/cli_main.cpp)
target_compile_definitions(elevate_cli PRIVATE ELEVATE_GIT_COMMIT="${ELEVATE_GIT_COMMIT}")
target_link_libraries(elevate_cli PRIVATE elevate_screens elevate_options)

add_executable(elevate_perf benchmarks/perf_main.cpp)
target_link_libraries(elevate_perf PRIVATE elevate_core elevate_options)

if(ELEVATE_BUILD_UI)
    include(cmake/Curses.cmake)
endif()
if(TARGET elevate_curses)
    add_executable(elevate src/main.cpp src/ui/curses_app.cpp)
    target_link_libraries(elevate PRIVATE elevate_screens elevate_curses elevate_options)
    message(STATUS "Elevate: building the curses interface")
else()
    message(STATUS "Elevate: no curses library - headless tools and tests only")
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(elevate_tests
        tests/test_main.cpp
        tests/test_basics.cpp
        tests/test_dispatch.cpp
        tests/test_system.cpp
        tests/test_ui.cpp
        tests/test_experiments.cpp
        tests/test_golden.cpp
    )
    target_link_libraries(elevate_tests PRIVATE elevate_screens elevate_options)
    foreach(suite basics dispatch system ui experiments golden)
        add_test(NAME ${suite} COMMAND elevate_tests ${suite})
        set_tests_properties(${suite} PROPERTIES TIMEOUT 900)
    endforeach()
endif()
