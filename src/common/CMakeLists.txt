add_library(common_lib STATIC
    utils/time.cpp
    network/network.cpp
)

# List headers for IDE visibility
target_sources(common_lib
    PUBLIC
        network/network.hpp
        protocol/chat.hpp
        protocol/codex.hpp
        utils/time.hpp
        utils/types.hpp
)

target_include_directories(common_lib
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# Ensure dependents use C++20
target_compile_features(common_lib PUBLIC cxx_std_20)

# required dependencies
find_package(Boost 1.70 REQUIRED COMPONENTS system)
find_package(Threads REQUIRED)

target_link_libraries(common_lib
    PUBLIC
        nlohmann_json::nlohmann_json
        Boost::system
        Threads::Threads
)
