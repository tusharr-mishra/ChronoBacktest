include(FetchContent)

find_package(Threads REQUIRED)

function(chrono_apply_warnings target_name)
  if(MSVC)
    target_compile_options(${target_name} PRIVATE /W4 /WX /permissive- /Zc:__cplusplus)
  else()
    target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
endfunction()

# Core library sources grow incrementally across Milestones 2 and 3.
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

set(CHRONO_EXISTING_SOURCES)
foreach(src ${CHRONO_CORE_SOURCES})
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${src}")
    list(APPEND CHRONO_EXISTING_SOURCES "${src}")
  endif()
endforeach()

if(CHRONO_EXISTING_SOURCES)
  add_library(chrono STATIC ${CHRONO_EXISTING_SOURCES})
  add_library(chrono::chrono ALIAS chrono)
  target_include_directories(chrono PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
  target_link_libraries(chrono PUBLIC Threads::Threads)
  target_compile_features(chrono PUBLIC cxx_std_20)
  chrono_apply_warnings(chrono)
endif()

if(CHRONO_BUILD_TESTS AND CHRONO_EXISTING_SOURCES)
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

  set(CHRONO_EXISTING_TESTS)
  foreach(test_src ${CHRONO_TEST_SOURCES})
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${test_src}")
      list(APPEND CHRONO_EXISTING_TESTS "${test_src}")
    endif()
  endforeach()

  if(CHRONO_EXISTING_TESTS)
    add_executable(chrono_tests ${CHRONO_EXISTING_TESTS})
    target_link_libraries(chrono_tests PRIVATE chrono::chrono Catch2::Catch2WithMain)
    chrono_apply_warnings(chrono_tests)
    catch_discover_tests(chrono_tests)
  endif()
endif()

if(CHRONO_BUILD_BENCHMARKS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/bench_engine.cpp" AND CHRONO_EXISTING_SOURCES)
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
  message(STATUS "CHRONO_BUILD_PYTHON=ON is reserved for Part 2 (nanobind bindings).")
endif()
