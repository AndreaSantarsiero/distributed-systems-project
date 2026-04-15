#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <span>
#include <string>

#include "network/network.hpp"
#include "ui/ftxui_chat_ui.hpp"
#include "utils/logger.hpp"
#include "utils/serialization.hpp"

using namespace chat::client;

namespace {

constexpr uint8_t MSG_NEW_CHAT     = 100;

// TODO da definire
// constexpr uint8_t MSG_DISPLAY_CHAT = ;

//Time to show in the UI for each message
std::string current_time_str() {
    auto now = std::chrono::system_clock::now();
    auto t   = std::chrono::system_clock::to_time_t(now);
    struct tm local{};
    localtime_r(&t, &local);
    char buf[9];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d",
                  local.tm_hour, local.tm_min, local.tm_sec);
    return buf;
}

}

int main(int argc, char* argv[]) {
    if (argc < 6) {
        std::fprintf(stderr,
            "Usage: %s <local_addr> <local_port> <broker_addr> <broker_port> <username>\n",
            argv[0]);
        return 1;
    }

    const std::string local_addr  = argv[1];
    const uint16_t    local_port  = static_cast<uint16_t>(std::stoi(argv[2]));
    const std::string broker_addr = argv[3];
    const uint16_t    broker_port = static_cast<uint16_t>(std::stoi(argv[4]));
    const std::string username    = argv[5];

    std::mutex mtx;
    chat::ui::AppStateSnapshot snapshot;
    snapshot.title       = "Replicated Chat";
    snapshot.connection  = chat::ui::ConnectionStatus::Connected;
    snapshot.status_line = broker_addr + ":" + std::to_string(broker_port);
    snapshot.footer_hint = "Enter: send | Esc: quit";

    // Network setup
    Network net;
    net.bind(local_addr, local_port);

    //TODO modificare la firma 
    net.start_reading([&](NetworkBufferFactory::Value buf, boost::asio::ip::udp::endpoint /*sender*/) {
        SerializedIStream stream(std::span<uint8_t>(buf->data(), buf->size()));

        while (stream.available() >= sizeof(uint8_t)) {
            uint8_t type;
            stream.deserialize_numeric(type);

            if (type == MSG_DISPLAY_CHAT) {
                // TODO format to be defined 
                if (stream.available() < sizeof(uint16_t)) break;
                uint16_t len;
                stream.deserialize_numeric(len);
                if (stream.available() < len) break;
                std::string text(len, '\0');
                stream.deserialize_indexed(text, len);

                chat::ui::ChatMessage msg{
                    .direction = chat::ui::MessageDirection::Incoming,
                    // TODO da completare
                    //.sender    = "",
                    .text      = text,
                    .timestamp = current_time_str(),
                };
                std::lock_guard l(mtx);
                snapshot.messages.push_back(std::move(msg));
            } else {
                Logger::get_or().log(LogLevel::WARN,
                    "Received unexpected message type: " + std::to_string(type), "CLIENT");
                break;
            }
        }
    });

    // UI setup
    chat::ui::FtxuiChatUi ui;

    auto state_provider = [&]() -> chat::ui::AppStateSnapshot {
        std::lock_guard l(mtx);
        return snapshot;
    };

    auto action_handler = [&](const chat::ui::UiAction& action) {
        if (action.type == chat::ui::UiAction::Type::Quit) {
            ui.Stop();
            return;
        }

        if (action.type == chat::ui::UiAction::Type::SendMessage) {
            const std::string& text = action.payload;

            auto tx_buf = net.request_tx_buffer();
            tx_buf->resize(MAX_UDP_PACKET_SIZE);
            SerializedOStream stream(std::span<uint8_t>(tx_buf->data(), tx_buf->size()));

            //Da capire come fare per l'uuid
            const uint64_t uuid = 0;
            const uint16_t len  = static_cast<uint16_t>(text.size());
            stream.serialize_numeric(MSG_NEW_CHAT);
            stream.serialize_numeric(uuid);
            stream.serialize_numeric(len);
            stream.serialize_indexed(text, len);

            const std::size_t msg_size =
                sizeof(MSG_NEW_CHAT) + sizeof(uuid) + sizeof(len) + len;

            net.send_to(
                std::span<uint8_t>(tx_buf->data(), msg_size),
                broker_addr, broker_port,
                [tx_buf = std::move(tx_buf)](boost::system::error_code ec, std::size_t) mutable {
                    if (ec)
                        Logger::get_or().log(LogLevel::ERROR,
                            "Send failed: " + ec.message(), "CLIENT");
                    tx_buf->clear();
                }
            );

            chat::ui::ChatMessage echo{
                .direction = chat::ui::MessageDirection::Outgoing,
                .sender    = username,
                .text      = text,
                .timestamp = current_time_str(),
            };
            std::lock_guard l(mtx);
            snapshot.messages.push_back(std::move(echo));
        }
    };

    ui.Run(state_provider, action_handler);
    return 0;
}
