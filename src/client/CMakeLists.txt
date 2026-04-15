add_library(client_ui_ftxui STATIC
    ui/ftxui_chat_ui.cpp
)

# List public headers for IDEs
target_sources(client_ui_ftxui PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/ui/chat_ui.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/ui/ftxui_chat_ui.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/network/network.cpp"
)

# Allow includes like: #include "ui/ftxui_chat_ui.hpp"
target_include_directories(client_ui_ftxui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# Keep consistent with the root project C++ standard
target_compile_features(client_ui_ftxui PUBLIC cxx_std_20)

# FTXUI targets are expected to be available from the root CMake
target_link_libraries(client_ui_ftxui PUBLIC
    ftxui::screen
    ftxui::dom
    ftxui::component
)

# Demo executable to test the UI without networking.
add_executable(client_demo_ui
    main.cpp
)

target_link_libraries(client_demo_ui PRIVATE
    client_ui_ftxui
    common_lib
)

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
target_link_libraries(client_demo_ui PRIVATE Threads::Threads)
