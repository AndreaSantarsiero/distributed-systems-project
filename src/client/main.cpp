#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <boost/asio/post.hpp>
#include <boost/asio/steady_timer.hpp>

#include "client/config/client_config.hpp"
#include "client/network/network.hpp"
#include "client/protocol/client_deserializer.hpp"
#include "client/protocol/message_handler.hpp"
#include "client/ui/ftxui_chat_ui.hpp"
#include "common/protocol/broker_message.hpp"
#include "common/utils/logger.hpp"

using namespace chat::client;
using chat::Logger;
using chat::LogLevel;
namespace ba = boost::asio;

std::string current_time_str() {
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    struct tm local{};
    localtime_r(&t, &local);
    char buf[9];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", local.tm_hour, local.tm_min, local.tm_sec);
    return buf;
}

class ClientApp : public MessageHandler {
public:
    ClientApp(Network& net, const std::string& broker_addr, uint16_t broker_port,
              const std::string& username,
              std::mutex& snapshot_mtx, chat::ui::AppStateSnapshot& snapshot)
    : net_(net)
    , broker_addr_(broker_addr)
    , broker_port_(broker_port)
    , username_(username)
    , snapshot_mtx_(snapshot_mtx)
    , snapshot_(snapshot)
    , keepalive_timer_(net.context())
    , retry_timer_(net.context())
    , liveness_timer_(net.context())
    {}

    void on_connectionack(const ConnectionAckMessage& msg) override {
        broker_uuid_.store(msg.broker());
        client_uuid_.store(msg.assigned_uuid());
        latest_committed_.store(msg.committed_index());
        connected_.store(true);
        Logger::get_or().log(LogLevel::INFO,
            "Connected: uuid=" + std::to_string(msg.assigned_uuid()) +
            " committed=" + std::to_string(msg.committed_index()), "CLIENT");
        {
            std::lock_guard l(snapshot_mtx_);
            snapshot_.connection = chat::ui::ConnectionStatus::Connected;
        }
        reset_liveness_timer();
        schedule_keepalive();
    }

    // ACK/NACK of a sent message
    void on_sendreqack(const SendRequestAckMessage& msg) override {
        bool has_pending;
        std::string rejected_text;
        {
            std::lock_guard l(pending_mtx_);
            if (msg.result()) { //cumulative ACK
                while (!pending_requests_.empty() && pending_requests_.front().first <= msg.req_id())
                    pending_requests_.erase(pending_requests_.begin());
            } else {    // NACK, request rejected
                bool found = false;
                std::size_t at = 0;
                for(; at < pending_requests_.size(); at++) {
                    auto& ref = pending_requests_.at(at);
                    if(ref.first != msg.req_id()) continue;
                    found = true;
                    const auto& payload = pending_requests_.front().second;
                    const auto sep = payload.find('\0');
                    rejected_text = (sep != std::string::npos) ? payload.substr(0, sep) : payload;
                }
                pending_requests_.erase(pending_requests_.begin() + at);
                if(found){
                    next_req_id_--;
                    for(; at < pending_requests_.size(); at++) {
                        auto& ref = pending_requests_.at(at);
                        ref.first--;
                    }
                }
            }
            has_pending = !pending_requests_.empty();
        }
        if (!rejected_text.empty()) {
            std::lock_guard l(snapshot_mtx_);
            snapshot_.messages.push_back({
                .direction = chat::ui::MessageDirection::System,
                .sender    = "",
                .text      = "Message rejected by server: \"" + rejected_text + "\"",
                .timestamp = current_time_str(),
            });
        }
        retry_timer_.cancel();
        if (has_pending) schedule_retry();
        reset_liveness_timer();
    }

    //New message committed
    void on_commsince(const CommittedSinceMessage& msg) override {
        reset_liveness_timer();
        latest_committed_.store(msg.latest_index());
        if(msg.uncommitted().empty()) Logger::get_or().log(LogLevel::DEBUG, "Received empty commited since", "CLIENT");
        else Logger::get_or().log(LogLevel::DEBUG, "Received "+std::to_string(msg.uncommitted().size())+" uncommitted messages.", "CLIENT");
        std::lock_guard l(snapshot_mtx_);
        for (const auto& entry : msg.uncommitted()) {
            if (entry.type() == ClientEntry::Type::MSG && entry.data().has_value()) {
                const auto payload = entry.data().value();
                const auto sep = payload.message().find('\0');
                const std::string text   = (sep != std::string::npos) ? payload.message().substr(0, sep)      : payload.message();
                const std::string sender = (sep != std::string::npos) ? payload.message().substr(sep + 1) + "@" +std::to_string(payload.sender().first) : "";
                const auto dir = (payload.sender().first == broker_uuid_.load() && payload.sender().second == client_uuid_.load())
                    ? chat::ui::MessageDirection::Outgoing
                    : chat::ui::MessageDirection::Incoming;
                snapshot_.messages.push_back({
                    .direction = dir,
                    .sender    = sender,
                    .text      = text,
                    .timestamp = current_time_str(),
                });
            }
        }
    }
    
    void send_message(const std::string& text) {
        if (!connected_.load()) return;
        const uint64_t req_id = next_req_id_.fetch_add(1);
        const std::string payload = text + '\0' + username_;
        bool was_empty;
        {
            std::lock_guard l(pending_mtx_);
            was_empty = pending_requests_.empty();
            pending_requests_.emplace_back(req_id, payload);
        }
        do_send_request(req_id, payload);
        if (was_empty)
            ba::post(net_.context(), [this]() { schedule_retry(); });
    }

    void send_disconnect() {
        if (!connected_.exchange(false)) return;
        chat::broker::ClientDisconnectionRequestMessage disc_msg(client_uuid_.load());
        auto tx_buf = net_.request_tx_buffer();
        tx_buf->resize(MAX_UDP_PACKET_SIZE);
        const auto written = disc_msg.serialize(*tx_buf);
        net_.send_to(
            std::span<uint8_t>(tx_buf->data(), written),
            broker_addr_, broker_port_,
            [tx_buf = std::move(tx_buf)](boost::system::error_code ec, std::size_t) mutable {
                if (ec)
                    Logger::get_or().log(LogLevel::ERROR, "Disconnect send failed: " + ec.message(), "CLIENT");
                Logger::get_or().log(LogLevel::INFO, "Successful send of disconnect request", "CLIENT");
                tx_buf->clear();
            }
        );
    }

private:
    void do_send_request(uint64_t req_id, const std::string& payload) {
        chat::broker::ClientSendRequestMessage broker_msg(client_uuid_.load(), req_id, payload);
        Logger::get_or().log(LogLevel::INFO, "Sending request id: "+std::to_string(req_id), "CLIENT");
        auto tx_buf = net_.request_tx_buffer();
        tx_buf->resize(MAX_UDP_PACKET_SIZE);
        const auto written = broker_msg.serialize(*tx_buf);
        net_.send_to(
            std::span<uint8_t>(tx_buf->data(), written),
            broker_addr_, broker_port_,
            [tx_buf = std::move(tx_buf), req_id](boost::system::error_code ec, std::size_t) mutable {
                if (ec)
                    Logger::get_or().log(LogLevel::ERROR, "Send failed: " + ec.message(), "CLIENT");
                Logger::get_or().log(LogLevel::INFO, "Successful send of send request id: "+std::to_string(req_id), "CLIENT");
                tx_buf->clear();
            }
        );
    }

    void schedule_retry() {
        retry_timer_.expires_after(ClientConfig::get().retry_interval());
        retry_timer_.async_wait([this](boost::system::error_code ec) {
            if (ec || !connected_.load()) return;
            Logger::get_or().log(LogLevel::INFO, "Retrying unacked requests", "CLIENT");
            std::vector<std::pair<uint64_t, std::string>> to_retry;
            {
                std::lock_guard l(pending_mtx_);
                to_retry.assign(pending_requests_.begin(), pending_requests_.end());
            }
            if (to_retry.empty()) return;
            for (const auto& [req_id, payload] : to_retry)
                do_send_request(req_id, payload);
            schedule_retry();
        });
    }

    void reset_liveness_timer() {
        liveness_timer_.expires_after(ClientConfig::get().broker_timeout());
        liveness_timer_.async_wait([this](boost::system::error_code ec) {
            if (ec || !connected_.load()) return;
            connected_.store(false);
            Logger::get_or().log(LogLevel::WARN, "Broker timeout, disconnected", "CLIENT");
            {
                std::lock_guard l(snapshot_mtx_);
                snapshot_.connection = chat::ui::ConnectionStatus::Disconnected;
            }
        });
    }

    void schedule_keepalive() {
        keepalive_timer_.expires_after(ClientConfig::get().keepalive_interval());
        keepalive_timer_.async_wait([this](boost::system::error_code ec) {
            if (ec || !connected_.load()) return;
            uint64_t oldest_req;
            {
                std::lock_guard l(pending_mtx_);
                oldest_req = pending_requests_.empty() ? 0 : pending_requests_.front().first;
            }
            chat::broker::ClientKeepAliveMessage ka_msg(client_uuid_.load(), oldest_req, latest_committed_.load());
            auto tx_buf = net_.request_tx_buffer();
            tx_buf->resize(MAX_UDP_PACKET_SIZE);
            const auto written = ka_msg.serialize(*tx_buf);
            net_.send_to(
                std::span<uint8_t>(tx_buf->data(), written),
                broker_addr_, broker_port_,
                [tx_buf = std::move(tx_buf)](boost::system::error_code ec2, std::size_t) mutable {
                    if (ec2)
                        Logger::get_or().log(LogLevel::ERROR, "Keepalive failed: " + ec2.message(), "CLIENT");
                    tx_buf->clear();
                }
            );
            schedule_keepalive();
        });
    }

    Network& net_;
    const std::string broker_addr_;
    const uint16_t broker_port_;
    const std::string username_;
    std::mutex& snapshot_mtx_;
    chat::ui::AppStateSnapshot& snapshot_;
    ba::steady_timer keepalive_timer_;
    ba::steady_timer retry_timer_;
    ba::steady_timer liveness_timer_;

    std::atomic<bool>     connected_{false};
    std::atomic<uint64_t> broker_uuid_{0};
    std::atomic<uint64_t> client_uuid_{0};
    std::atomic<uint64_t> latest_committed_{0};
    std::atomic<uint64_t> next_req_id_{1};

    std::mutex pending_mtx_;
    std::vector<std::pair<uint64_t, std::string>> pending_requests_;
};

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
    const std::string username = argv[5];

    std::mutex snapshot_mtx;
    chat::ui::AppStateSnapshot snapshot;
    snapshot.title       = "Replicated Chat";
    snapshot.connection  = chat::ui::ConnectionStatus::Connecting;
    snapshot.status_line = broker_addr + ":" + std::to_string(broker_port);
    snapshot.footer_hint = "Enter: send | Esc: quit";

    Network net;
    net.bind(local_addr, local_port);

    chat::ui::FtxuiChatUi ui;
    ClientApp app(net, broker_addr, broker_port, username, snapshot_mtx, snapshot);

    net.start_reading([&app](NetworkBufferFactory::Value buf, ba::ip::udp::endpoint) {
        MessageDeserializer deser(std::span<uint8_t>(buf->data(), buf->size()));
        if (!deser.valid()) {
            Logger::get_or().log(LogLevel::WARN, "Received invalid packet", "CLIENT");
            return;
        }
        Logger::get_or().log(LogLevel::DEBUG, "Received packet from broker of size: "+std::to_string(buf->size()), "CLIENT");
        auto msg = deser.get_message();
        if (msg) msg->get_handled(app);
    });

    // Send connection request
    {
        chat::broker::ClientConnectionRequestMessage conn_req;
        auto tx_buf = net.request_tx_buffer();
        tx_buf->resize(MAX_UDP_PACKET_SIZE);
        const auto written = conn_req.serialize(*tx_buf);
        net.send_to(
            std::span<uint8_t>(tx_buf->data(), written),
            broker_addr, broker_port,
            [tx_buf = std::move(tx_buf)](boost::system::error_code ec, std::size_t) mutable {
                if (ec)
                    Logger::get_or().log(LogLevel::ERROR,
                        "Connection request failed: " + ec.message(), "CLIENT");
                Logger::get_or().log(LogLevel::INFO, "Successful send of connection request", "CLIENT");
                tx_buf->clear();
            }
        );
    }

    auto state_provider = [&]() -> chat::ui::AppStateSnapshot {
        std::lock_guard l(snapshot_mtx);
        return snapshot;
    };

    auto action_handler = [&](const chat::ui::UiAction& action) {
        if (action.type == chat::ui::UiAction::Type::Quit) {
            app.send_disconnect();
            ui.Stop();
            return;
        }
        if (action.type == chat::ui::UiAction::Type::SendMessage) {
            app.send_message(action.payload);
        }
    };

    ui.Run(state_provider, action_handler);
    return 0;
}
