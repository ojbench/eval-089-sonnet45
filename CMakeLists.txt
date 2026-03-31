cmake_minimum_required(VERSION 3.10)
project(BuddyAllocator)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add compiler warnings
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")

# Main executable
add_executable(code test.cpp)

# Include directory for src.hpp
target_include_directories(code PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
