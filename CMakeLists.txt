cmake_minimum_required(VERSION 3.16)
project(exchange_core CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Release)
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native")

find_package(Boost 1.90 REQUIRED)

add_executable(exchange_core src/main.cpp)
target_include_directories(exchange_core PRIVATE src ${Boost_INCLUDE_DIRS})
target_link_libraries(exchange_core PRIVATE ${Boost_LIBRARIES})

add_executable(bench benchmarks/bench.cpp)
target_include_directories(bench PRIVATE src ${Boost_INCLUDE_DIRS})
target_link_libraries(bench PRIVATE ${Boost_LIBRARIES})