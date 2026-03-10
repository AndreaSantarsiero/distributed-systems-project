add_executable(broker_app
    ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/broker.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/state/broker_state.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/state/init_state.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/protocol/broker_message.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/protocol/message_handler.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/network/network_map.cpp
)

target_include_directories(broker_app PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(broker_app
    PRIVATE
        common_lib
)



# Ensure it uses C++20 if not inherited
target_compile_features(broker_app PRIVATE cxx_std_20)
