cmake_minimum_required(VERSION 3.15)
project(MPMCQueue VERSION 1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Optimization flags
if(MSVC)
    add_compile_options(/O2 /arch:AVX2)
else()
    add_compile_options(-O3 -march=native)
endif()

include_directories(include)

add_executable(mpmc_benchmark src/main.cpp)

# Enable threading
find_package(Threads REQUIRED)
target_link_libraries(mpmc_benchmark PRIVATE Threads::Threads)
