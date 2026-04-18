# --- Unit test executable ---
add_executable(unit_tests
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/network/test_broker_map.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/protocol/test_deserialization.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/protocol/test_message_roundtrip.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/protocol/test_serialization.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/log/test_log_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/log/test_log_structured.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/state/test_broker_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/state/test_candidate_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/state/test_init_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/state/test_leader_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/state/test_voter_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/broker/state/test_worker_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/client/protocol/test_serialization.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/client/protocol/test_deserialization.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/client/protocol/test_message_roundtrip.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/client/log/test_log_state.cpp"
)

target_include_directories(unit_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(unit_tests
    PRIVATE
        broker_lib
        client_lib
        common_lib
        GTest::gmock
        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(unit_tests)