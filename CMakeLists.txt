cmake_minimum_required(VERSION 3.15)
project(ReplicatedChat VERSION 1.0 LANGUAGES CXX)

# Defining C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set bin/ as output directory
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Adding project folders
add_subdirectory(src/common)
add_subdirectory(src/client)
add_subdirectory(src/server)
