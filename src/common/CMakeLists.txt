# required dependencies
find_package(Boost REQUIRED)
find_package(Threads REQUIRED)

add_library(common_lib STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/utils/serialization.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/utils/logger.cpp"
)

target_include_directories(common_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(common_lib PUBLIC
    Boost::boost
)
