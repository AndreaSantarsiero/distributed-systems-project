cmake_minimum_required(VERSION 4.2)
project(ReplicatedChat VERSION 1.0 LANGUAGES CXX)


# --- Global settings ---
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


# Put all executables in a single bin/ directory
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Helpful for IDEs / tooling
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Default build type for single-config generators
if (NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
  set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug Release RelWithDebInfo MinSizeRel)
endif()

# Warnings
option(RC_ENABLE_WARNINGS "Enable compiler warnings" ON)
if (RC_ENABLE_WARNINGS)
  if (MSVC)
    add_compile_options(/W4 /permissive-)
  else()
    add_compile_options(-Wall -Wextra -Wpedantic)
  endif()
endif()


# --- External dependencies ---
include(FetchContent)

# FTXUI is required by the client UI.
# FetchContent_Declare(
#     ftxui
#     GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI.git
#     GIT_TAG v6.1.9
# )
# FetchContent_MakeAvailable(ftxui)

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
# add_subdirectory(src/client)
add_subdirectory(src/broker)
add_subdirectory(src/test)
