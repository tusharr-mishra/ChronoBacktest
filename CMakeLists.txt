cmake_minimum_required(VERSION 3.24)
project(ChronoBacktest VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CHRONO_BUILD_TESTS "Build the Catch2 unit and invariant test suite" ON)
option(CHRONO_BUILD_BENCHMARKS "Build the Google Benchmark harness" ON)
option(CHRONO_BUILD_PYTHON "Build nanobind Python extension (Part 2)" OFF)

if(CHRONO_BUILD_TESTS)
  enable_testing()
endif()

add_subdirectory(cpp)
