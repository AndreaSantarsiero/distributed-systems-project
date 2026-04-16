# --- Unit test executable ---
add_executable(unit_tests
    "${CMAKE_CURRENT_SOURCE_DIR}/test_serialization.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_chat_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_broker_map.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_message_roundtrip.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_deserializer_errors.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_log_structured.cpp"
)

target_include_directories(unit_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(unit_tests
    PRIVATE
        broker_lib
        common_lib
        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(unit_tests)