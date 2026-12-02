cmake_minimum_required(VERSION 3.20)
project(mandelbrot
    VERSION 1.0.0
    DESCRIPTION "Modular C++20/23 Branchless Mandelbrot Renderer with Parallel Task Scheduling"
    LANGUAGES CXX
)

# Use C++20 by default for portability across GCC 11.5 (Dijkstra) and Clang 23 (local),
# while allowing -DCMAKE_CXX_STANDARD=23 when desired.
if(NOT DEFINED CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 20)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(MB_ENABLE_NATIVE_OPT "Enable -march=native optimizations in Release builds" ON)
option(MB_BUILD_TESTS "Build correctness and unit tests" ON)

find_package(Threads REQUIRED)

# Header-only core library (keeps hot-path fractal evaluation fully inlinable)
add_library(mb_core INTERFACE)
target_include_directories(mb_core INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_link_libraries(mb_core INTERFACE Threads::Threads)

target_compile_options(mb_core INTERFACE
    -Wall -Wextra -Wpedantic
    -ffp-contract=off
    $<$<CONFIG:Release>:-O3>
    $<$<AND:$<CONFIG:Release>,$<BOOL:${MB_ENABLE_NATIVE_OPT}>>:-march=native>
)

# Main executable
add_executable(mandelbrot src/main.cpp)
target_link_libraries(mandelbrot PRIVATE mb_core)

set_target_properties(mandelbrot PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

if(MB_BUILD_TESTS)
    enable_testing()
    add_executable(mb_tests tests/correctness_test.cpp)
    target_link_libraries(mb_tests PRIVATE mb_core)
    set_target_properties(mb_tests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(NAME correctness_test COMMAND mb_tests)
endif()
