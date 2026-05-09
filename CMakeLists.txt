cmake_minimum_required(VERSION 4.2)
project(ReplicatedChat VERSION 1.0 LANGUAGES CXX)


set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(RC_ENABLE_WARNINGS "Enable compiler warnings" ON)
add_compile_options(-Wall -Wextra -Wpedantic)

option(RELEASE "Release build" ON)
add_compile_options(-O0 -g)

option(RC_ENABLE_COVERAGE "Enable code coverage" OFF)
if(RC_ENABLE_COVERAGE)
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()

include(FetchContent)

# FTXUI is required by the client UI.
FetchContent_Declare(
    ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI.git
    GIT_TAG v6.1.9
)
FetchContent_MakeAvailable(ftxui)

# Google Test for unit testing
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()

# --- Project subdirectories ---
add_subdirectory(src/common)
add_subdirectory(src/broker)
add_subdirectory(src/client)
add_subdirectory(src/test)
