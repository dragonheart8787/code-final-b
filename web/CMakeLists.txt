# Web build, separate from the desktop project so that it cannot change it.
#   with emcmake: elevate.js + elevate.wasm (the web page)
#   natively:     elevate_web_replay (reference side of the consistency check)
cmake_minimum_required(VERSION 3.16)
project(ElevateWeb LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
# Deliberately absent: analytics/benchmark.cpp and optimization/optimizer.cpp.
# They use std::thread, and the page must work without cross origin isolation.
set(ENGINE_SOURCES
    ${ROOT}/src/core/types.cpp
    ${ROOT}/src/core/config.cpp
    ${ROOT}/src/analytics/statistics.cpp
    ${ROOT}/src/analytics/metrics.cpp
    ${ROOT}/src/analytics/export.cpp
    ${ROOT}/src/simulation/simulation.cpp
    ${ROOT}/src/simulation/interventions.cpp
    ${ROOT}/src/simulation/invariants.cpp
    ${ROOT}/src/simulation/persistence.cpp
    ${ROOT}/src/dispatcher/strategy.cpp
    ${ROOT}/src/dispatcher/controller.cpp
    ${ROOT}/src/algorithms/factory.cpp
    ${ROOT}/src/algorithms/teacher.cpp
    ${ROOT}/src/algorithms/classic_schedulers.cpp
    ${ROOT}/src/algorithms/cost_based.cpp
    ${ROOT}/src/ui/session.cpp
)

if(EMSCRIPTEN)
    add_executable(elevate bridge.cpp ${ENGINE_SOURCES})
    target_compile_options(elevate PRIVATE -Wall -Wextra -Werror -fwasm-exceptions)
    set(_functions
        _el_new _el_error _el_key _el_advance _el_steps _el_choose_algorithm
        _el_choose_scenario _el_toggle_elevator _el_state _el_options _el_hash _el_save
        _el_load _malloc _free)
    string(REPLACE ";" "," _functions "${_functions}")
    target_link_options(elevate PRIVATE
        --no-entry
        -fwasm-exceptions
        -sMODULARIZE=1
        -sEXPORT_NAME=createElevate
        -sENVIRONMENT=web,node
        -sALLOW_MEMORY_GROWTH=1
        -sSTACK_SIZE=1048576
        -sDYNAMIC_EXECUTION=0
        "-sEXPORTED_FUNCTIONS=${_functions}"
        -sEXPORTED_RUNTIME_METHODS=cwrap,UTF8ToString,stringToUTF8,lengthBytesUTF8)
else()
    add_executable(elevate_web_replay replay_main.cpp bridge.cpp ${ENGINE_SOURCES})
    if(MSVC)
        target_compile_options(elevate_web_replay PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(elevate_web_replay PRIVATE -Wall -Wextra)
    endif()
    set(_targets elevate_web_replay)
endif()

foreach(_target elevate elevate_web_replay)
    if(TARGET ${_target})
        target_include_directories(${_target} PRIVATE ${ROOT}/include ${CMAKE_CURRENT_SOURCE_DIR})
    endif()
endforeach()
