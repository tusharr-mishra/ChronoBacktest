include(FetchContent)

find_package(Threads REQUIRED)

function(chrono_apply_warnings target_name)
  if(MSVC)
    target_compile_options(${target_name} PRIVATE /W4 /WX /permissive- /Zc:__cplusplus)
  else()
    target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
endfunction()

set(CHRONO_CORE_SOURCES
  src/data_feed.cpp
  src/indicators.cpp
  src/execution_sim.cpp
  src/risk_manager.cpp
  src/portfolio.cpp
  src/strategy.cpp
  src/metrics.cpp
  src/engine.cpp
)

add_library(chrono STATIC ${CHRONO_CORE_SOURCES})
add_library(chrono::chrono ALIAS chrono)
target_include_directories(chrono PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(chrono PUBLIC Threads::Threads)
target_compile_features(chrono PUBLIC cxx_std_20)
set_target_properties(chrono PROPERTIES POSITION_INDEPENDENT_CODE ON)
chrono_apply_warnings(chrono)

if(CHRONO_BUILD_TESTS)
  FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.7.1
  )
  FetchContent_MakeAvailable(Catch2)
  list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
  include(Catch)

  set(CHRONO_TEST_SOURCES
    tests/test_ring_buffer.cpp
    tests/test_indicators.cpp
    tests/test_data_feed.cpp
    tests/test_execution_slippage.cpp
    tests/test_portfolio_accounting.cpp
    tests/test_lookahead_invariant.cpp
    tests/test_walk_forward_core.cpp
  )

  add_executable(chrono_tests ${CHRONO_TEST_SOURCES})
  target_link_libraries(chrono_tests PRIVATE chrono::chrono Catch2::Catch2WithMain)
  chrono_apply_warnings(chrono_tests)
  catch_discover_tests(chrono_tests)
endif()

if(CHRONO_BUILD_BENCHMARKS)
  set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    benchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG v1.9.0
  )
  FetchContent_MakeAvailable(benchmark)

  add_executable(bench_engine benchmarks/bench_engine.cpp)
  target_link_libraries(bench_engine PRIVATE chrono::chrono benchmark::benchmark_main)
  chrono_apply_warnings(bench_engine)
endif()

if(CHRONO_BUILD_PYTHON)
  find_package(Python 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
  execute_process(
    COMMAND "${Python_EXECUTABLE}" -m nanobind --cmake_dir
    OUTPUT_STRIP_TRAILING_WHITESPACE
    OUTPUT_VARIABLE nanobind_ROOT
    RESULT_VARIABLE nanobind_RESULT
  )
  if(NOT nanobind_RESULT EQUAL 0)
    message(FATAL_ERROR "Failed to locate nanobind CMake directory via Python.")
  endif()
  find_package(nanobind CONFIG REQUIRED)

  # NOMINSIZE ensures full speed optimization (/O2 / -O3) instead of size optimization.
  nanobind_add_module(_chrono_core NOMINSIZE bindings/nanobind_module.cpp)
  target_link_libraries(_chrono_core PRIVATE chrono::chrono)
  target_compile_features(_chrono_core PRIVATE cxx_std_20)
  if(MSVC)
    target_compile_options(chrono PRIVATE /O2 /Ob2)
    target_compile_options(_chrono_core PRIVATE /O2 /Ob2)
  else()
    target_compile_options(chrono PRIVATE -O3)
    target_compile_options(_chrono_core PRIVATE -O3)
  endif()
  install(TARGETS _chrono_core LIBRARY DESTINATION chrono_backtest)
endif()
