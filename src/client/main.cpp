#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "ui/ftxui_chat_ui.hpp"
#include "protocol/chat.hpp"
#include "protocol/codex.hpp"
#include "utils/time.hpp"
#include "utils/types.hpp"

using namespace std::chrono_literals;



namespace {

    /**
     * @brief Helper to format a unix timestamp into a string for the UI
     */
    std::string format_time_for_ui(uint64_t timestamp_ms) {
        auto local = utils::time::to_local_time(timestamp_ms);
        char buffer[10];
        std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", local.hour, local.minute, local.second);
        return std::string(buffer);
    }

    struct SharedState {
        std::mutex mtx;
        chat::ui::AppStateSnapshot snapshot;
        types::SessionId session_id = "test-session-001";
        types::VectorClock local_clock = {0}; // Simplified: one element for the client
        uint64_t next_ui_id = 1;
    };
}



int main(int argc, char* argv[]) {
    SharedState state;
    
    // Initial UI state
    {
        std::lock_guard<std::mutex> lock(state.mtx);
        state.snapshot.title = "Replicated Chat (Demo)";
        state.snapshot.connection = chat::ui::ConnectionStatus::Connected;
        state.snapshot.status_line = "Running simulation with UI & Common Protocol";
        state.snapshot.footer_hint = "Enter: send | Esc: quit";
        
        state.snapshot.messages.push_back(chat::ui::ChatMessage{
            .direction = chat::ui::MessageDirection::System,
            .sender = "SYSTEM",
            .text = "UI test started. A new incoming message will appear every 5 seconds.",
            .timestamp = format_time_for_ui(utils::time::now_ms()),
            .id = state.next_ui_id++
        });
    }

    std::atomic<bool> running{true};


    // Background thread: simulate incoming messages from a broker every 5 seconds
    std::thread simulation_thread([&] {
        int counter = 1;
        while (running.load(std::memory_order_acquire)) {
            std::this_thread::sleep_for(7s);
            if (!running.load(std::memory_order_acquire)) break;

            // 1. Simulate a JSON string arriving from a Broker
            chat::common::DeliverPayload deliver_payload{
                .session_id = state.session_id,
                .causal_clock = {1, (uint32_t)counter}, // Simulated sequence
                .total_order_seq = (uint64_t)counter,
                .timestamp = utils::time::now_ms(),
                .from = "Alice",
                .text = "Simulated delivery from network #" + std::to_string(counter++)
            };

            chat::common::Message broker_msg{
                .type = chat::common::MsgType::DELIVER,
                .payload = deliver_payload
            };

            // 2. Encode to JSON (simulation of network packet)
            std::string serialized = codex::encode(broker_msg);

            // 3. Decode back and process
            auto incoming_msg = codex::decode<chat::common::Message>(serialized);
            if (incoming_msg.type == chat::common::MsgType::DELIVER) {
                auto payload = incoming_msg.payload.get<chat::common::DeliverPayload>();
                
                chat::ui::ChatMessage ui_msg{
                    .direction = chat::ui::MessageDirection::Incoming,
                    .sender = payload.from,
                    .text = payload.text,
                    .timestamp = format_time_for_ui(payload.timestamp),
                };

                {
                    std::lock_guard<std::mutex> lock(state.mtx);
                    ui_msg.id = state.next_ui_id++;
                    state.snapshot.messages.push_back(std::move(ui_msg));
                }
            }
        }
    });


    // UI Initialization
    chat::ui::FtxuiChatUi ui;

    auto state_provider = [&]() -> chat::ui::AppStateSnapshot {
        std::lock_guard<std::mutex> lock(state.mtx);
        return state.snapshot;
    };

    auto action_handler = [&](const chat::ui::UiAction& action) {
        if (action.type == chat::ui::UiAction::Type::Quit) {
            running.store(false, std::memory_order_release);
            return;
        }

        if (action.type == chat::ui::UiAction::Type::SendMessage) {
            // 1. Prepare outgoing payload using protocol standards
            uint64_t now = utils::time::now_ms();
            
            chat::common::SendPayload send_payload;
            {
                std::lock_guard<std::mutex> lock(state.mtx);
                state.local_clock[0]++; // Increment local logical time
                send_payload.session_id = state.session_id;
                send_payload.causal_clock = state.local_clock;
                send_payload.timestamp = now;
                send_payload.text = action.payload;
            }

            chat::common::Message outgoing_msg{
                .type = chat::common::MsgType::SEND,
                .payload = send_payload
            };

            // 2. Encode to JSON (this would be sent to the broker)
            std::string encoded = codex::encode(outgoing_msg);

            // 3. Update the UI for visual feedback (local echo)
            chat::ui::ChatMessage ui_echo{
                .direction = chat::ui::MessageDirection::Outgoing,
                .sender = "You",
                .text = action.payload,
                .timestamp = format_time_for_ui(now),
            };

            {
                std::lock_guard<std::mutex> lock(state.mtx);
                ui_echo.id = state.next_ui_id++;
                state.snapshot.messages.push_back(std::move(ui_echo));
            }
            return;
        }
    };

    ui.Run(state_provider, action_handler);

    
    running.store(false, std::memory_order_release);
    if (simulation_thread.joinable())
        simulation_thread.join();

    return 0;
}
