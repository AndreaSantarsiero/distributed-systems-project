cmake_minimum_required(VERSION 3.15)
project(ReplicatedChat VERSION 1.0 LANGUAGES CXX)


# --- Global settings ---
set(CMAKE_CXX_STANDARD 20)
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


# --- Dependencies: FTXUI ---
#  1) If FTXUI is installed, use it
#  2) Otherwise fetch it so the project builds out-of-the-box
include(FetchContent)

find_package(ftxui CONFIG QUIET)
if (NOT ftxui_FOUND)
  message(STATUS "FTXUI not found via find_package(). Fetching it with FetchContent...")

  FetchContent_Declare(
    ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI.git
    GIT_TAG        v5.0.0
  )
  
  FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
  )

  FetchContent_MakeAvailable(ftxui json)
endif()


# --- Project subdirectories ---
add_subdirectory(src/common)
add_subdirectory(src/client)
add_subdirectory(src/broker)
