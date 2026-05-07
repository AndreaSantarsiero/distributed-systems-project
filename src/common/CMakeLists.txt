# required dependencies
find_package(Boost REQUIRED)

add_library(common_lib STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/log/chat_message.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/log/entry.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/log/client_entry.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/net/net_descriptor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/protocol/client_message.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/protocol/broker_message.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/utils/serialization.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/utils/logger.cpp"
)

target_include_directories(common_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(common_lib PUBLIC
    Boost::boost
)
