cmake_minimum_required(VERSION 3.14)
project(RateGuard CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  add_compile_options(/W4 /EHsc)
else()
  add_compile_options(-Wall -Wextra)
endif()

add_library(rateguard INTERFACE)
target_include_directories(rateguard INTERFACE include)

add_executable(rateguard_demo src/main.cpp)
target_link_libraries(rateguard_demo rateguard)

add_executable(rateguard_sim src/sim_main.cpp)
target_link_libraries(rateguard_sim rateguard)

add_executable(rateguard_bench src/bench_main.cpp)
target_link_libraries(rateguard_bench rateguard)

enable_testing()
add_executable(rateguard_tests
  tests/test_main.cpp
  tests/test_fixed_window.cpp
  tests/test_sliding_window_log.cpp
  tests/test_token_bucket.cpp
  tests/test_sliding_window_counter.cpp
  tests/test_boundary_comparison.cpp
  tests/test_workload.cpp
  tests/test_simulator.cpp
  tests/test_cli_args.cpp
  tests/test_sorting.cpp
  tests/test_alloc_tracker.cpp
  tests/test_benchmark.cpp
  tests/test_circular_buffer.cpp
  tests/test_integration.cpp
  tests/test_edge_cases.cpp)
target_link_libraries(rateguard_tests rateguard)
add_test(NAME all COMMAND rateguard_tests)