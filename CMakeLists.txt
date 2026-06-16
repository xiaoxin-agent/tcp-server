cmake_minimum_required(VERSION 3.14)
project(cephyr VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Options
option(CEPHYR_BUILD_BENCH "Build benchmarks" ON)
option(CEPHYR_BUILD_TESTS "Build tests" ON)

# Library
add_library(cephyr
    src/reactor.cpp
    src/connection.cpp
    src/worker.cpp
    src/thread_pool.cpp
    src/acceptor.cpp
    src/server.cpp
)

target_include_directories(cephyr PUBLIC include)
target_compile_options(cephyr PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(cephyr PRIVATE pthread)

# Executable
add_executable(cephyr_server src/main.cpp)
target_link_libraries(cephyr_server PRIVATE cephyr)

# Tests
if(CEPHYR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Benchmarks
if(CEPHYR_BUILD_BENCH)
    add_subdirectory(bench)
endif()
