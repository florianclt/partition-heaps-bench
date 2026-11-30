cmake_minimum_required(VERSION 3.16)
project(partition-heaps-bench LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(PQBENCH_NATIVE "Compile with -march=native" ON)

add_library(pqbench_core INTERFACE)
target_include_directories(pqbench_core INTERFACE include)
target_compile_options(pqbench_core INTERFACE -Wall -Wextra)
if(PQBENCH_NATIVE)
  target_compile_options(pqbench_core INTERFACE -march=native)
endif()

enable_testing()

add_executable(test_heaps tests/test_heaps.cpp)
target_link_libraries(test_heaps PRIVATE pqbench_core)
add_test(NAME heaps COMMAND test_heaps)

add_library(pqbench_graph STATIC src/graph.cpp)
target_link_libraries(pqbench_graph PUBLIC pqbench_core)

add_executable(test_workloads tests/test_workloads.cpp)
target_link_libraries(test_workloads PRIVATE pqbench_graph)
add_test(NAME workloads COMMAND test_workloads)

add_executable(pqbench src/main.cpp)
target_link_libraries(pqbench PRIVATE pqbench_graph)