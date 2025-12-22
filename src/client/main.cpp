#include "ui/ftxui_chat_ui.hpp"

#include <atomic>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>

using namespace std::chrono_literals;



namespace {

    // Format current time as "HH:MM:SS"
    std::string NowTimeString() {
        auto t = std::time(nullptr);
        std::tm tm{};
    #if defined(_WIN32)
        localtime_s(&tm, &t);
    #else
        localtime_r(&t, &tm);
    #endif
        std::ostringstream oss;
        oss << std::put_time(&tm, "%H:%M:%S");
        return oss.str();
    }

    struct SharedState {
        std::mutex mtx;
        chat::ui::AppStateSnapshot snapshot;
        std::uint64_t next_id = 1;
    };
}



int main() {
    SharedState state;
    {
        std::lock_guard<std::mutex> lock(state.mtx);
        state.snapshot.title = "Replicated Chat (UI Test)";
        state.snapshot.connection = chat::ui::ConnectionStatus::Connected;
        state.snapshot.status_line = "Connected (simulated)";
        state.snapshot.footer_hint = "Enter: send | PgUp/PgDn/Arrows/Wheel: scroll | Esc: quit";
        state.snapshot.messages.push_back(chat::ui::ChatMessage{
            .direction = chat::ui::MessageDirection::System,
            .sender = "SYSTEM",
            .text = "UI test started. A new incoming message will appear every 5 seconds.",
            .timestamp = NowTimeString(),
            .id = state.next_id++
        });
    }

    std::atomic<bool> running{true};



    // Background thread: simulate incoming messages every 5 seconds
    std::thread incoming_thread([&] {
        int counter = 1;
        while (running.load(std::memory_order_acquire)) {
            std::this_thread::sleep_for(5s);
            if (!running.load(std::memory_order_acquire)) break;

            chat::ui::ChatMessage msg;
            msg.direction = chat::ui::MessageDirection::Incoming;
            msg.sender = "Alice";
            msg.text = "Simulated incoming message #" + std::to_string(counter++);
            msg.timestamp = NowTimeString();

            {
                std::lock_guard<std::mutex> lock(state.mtx);
                msg.id = state.next_id++;
                state.snapshot.messages.push_back(std::move(msg));
            }
        }
    });


    // UI
    chat::ui::FtxuiChatUi ui;

    auto state_provider = [&]() -> chat::ui::AppStateSnapshot {
        std::lock_guard<std::mutex> lock(state.mtx);
        return state.snapshot; // copy snapshot for the UI
    };


    auto action_handler = [&](const chat::ui::UiAction& action) {
        if (action.type == chat::ui::UiAction::Type::Quit) {
            running.store(false, std::memory_order_release);
            return;
        }

        if (action.type == chat::ui::UiAction::Type::SendMessage) {
            // In a real client you'd pass this to the controller/network layer
            chat::ui::ChatMessage msg;
            msg.direction = chat::ui::MessageDirection::Outgoing;
            msg.sender = "You";
            msg.text = action.payload;
            msg.timestamp = NowTimeString();

            std::lock_guard<std::mutex> lock(state.mtx);
            msg.id = state.next_id++;
            state.snapshot.messages.push_back(std::move(msg));
            return;
        }

        // Connect/Disconnect not used in this minimal test
    };

    ui.Run(state_provider, action_handler);

    
    // UI loop ended (Esc or Quit)
    running.store(false, std::memory_order_release);

    if (incoming_thread.joinable())
        incoming_thread.join();

    return 0;
}
