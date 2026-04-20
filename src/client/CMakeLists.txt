add_library(client_lib STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/network/network.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/ui/ftxui_chat_ui.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/log/log_state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/protocol/client_deserializer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/protocol/client_message.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/protocol/message_handler.cpp"
)

# Allow includes like: #include "ui/ftxui_chat_ui.hpp"
target_include_directories(client_lib PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
)

target_link_libraries(client_lib PUBLIC
    "common_lib"
    "ftxui::screen"
    "ftxui::dom"
    "ftxui::component"
)

# Demo executable to test the UI without networking.
add_executable(client_app
    "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp"
)

target_link_libraries(client_app PRIVATE
    "client_lib"
    "broker_lib"
    "common_lib"
)