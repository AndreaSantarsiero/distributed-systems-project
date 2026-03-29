find_package(Boost REQUIRED)

add_library(common_lib STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/network/network.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/state/chat_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/utils/serialization.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/utils/logger.cpp"
)

# List headers for IDE visibility
target_sources(common_lib
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/network/network.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/state/chat_state.hpp"

)

target_include_directories(common_lib
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# Ensure dependents use C++20
target_compile_features(common_lib PUBLIC cxx_std_20)

# required dependencies
find_package(Boost REQUIRED)
find_package(Threads REQUIRED)

target_link_libraries(common_lib
    PUBLIC
        Boost::boost
)
