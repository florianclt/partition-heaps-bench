cmake_minimum_required(VERSION 3.16)
project(partition_heaps_bench LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(PQBENCH_NATIVE "Compile with -march=native" ON)
if(PQBENCH_NATIVE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-march=native)
endif()
add_compile_options(-Wall -Wextra)

add_library(pqbench_core src/graph.cpp)
target_include_directories(pqbench_core PUBLIC include)

add_executable(pqbench src/main.cpp)
target_link_libraries(pqbench PRIVATE pqbench_core)

enable_testing()
add_executable(test_heaps tests/test_heaps.cpp)
target_include_directories(test_heaps PRIVATE include)
add_test(NAME heaps COMMAND test_heaps)
