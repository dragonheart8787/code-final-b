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
)
target_include_directories(elevate_core PUBLIC include)
target_link_libraries(elevate_core PUBLIC Threads::Threads PRIVATE elevate_options)

include(CTest)
if(BUILD_TESTING)
    add_executable(elevate_tests
        tests/test_main.cpp
        tests/test_basics.cpp
        tests/test_dispatch.cpp
        tests/test_system.cpp
    )
    target_link_libraries(elevate_tests PRIVATE elevate_core elevate_options)
    foreach(suite basics dispatch system)
        add_test(NAME ${suite} COMMAND elevate_tests ${suite})
        set_tests_properties(${suite} PROPERTIES TIMEOUT 900)
    endforeach()
endif()
