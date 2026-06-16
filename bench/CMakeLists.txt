cmake_minimum_required(VERSION 3.14)
project(cephyr-bench LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

# Check if Google Benchmark is available
find_package(benchmark QUIET)

if(benchmark_FOUND)
    add_executable(cephyr_bench benchmark.cpp)
    target_link_libraries(cephyr_bench PRIVATE benchmark::benchmark Threads::Threads)
else()
    # Fallback: build a manual benchmark client
    add_executable(cephyr_bench benchmark.cpp)
    target_link_libraries(cephyr_bench PRIVATE Threads::Threads)
endif()
