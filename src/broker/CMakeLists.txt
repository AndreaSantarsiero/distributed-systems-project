add_executable(broker_app
    "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/state/broker_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/state/init_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/state/leader_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/state/worker_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/state/candidate_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/state/voter_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/protocol/broker_message.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/protocol/message_handler.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/protocol/broker_deserializer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/network/network_map.cpp"
)

target_include_directories(broker_app PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(broker_app
    PRIVATE
        common_lib
)
