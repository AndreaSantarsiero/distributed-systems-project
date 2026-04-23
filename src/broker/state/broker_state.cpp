#include "broker/state/broker_state.hpp"

#include "broker/i_broker.hpp"
#include "broker/config/broker_config.hpp"
#include "broker/network/network_map.hpp"

#include "common/protocol/client_message.hpp"
#include "common/protocol/broker_message.hpp"
#include "common/utils/logger.hpp"

#include <chrono>
#include <string>
#include <unordered_map>

namespace chat::broker {

std::size_t majority(std::size_t how_many) {
    return how_many/2 + 1;
}

BrokerState::BrokerState(IBroker& broker) 
: broker_(broker)
, log_state_(LogState(0, 0))
, net_map_()
, client_map_()
, client_liveness_timer_(broker_.ctx()) {
    client_liveness_cb();
}

IBroker& BrokerState::broker() {
    return broker_;
}

const IBroker& BrokerState::broker() const {
    return broker_;
}

LogState& BrokerState::log() {
    return log_state_;
}

BrokerMap& BrokerState::broker_map() {
    return net_map_;
}

BrokerMap& BrokerState::client_map() {
    return client_map_;
}

uint64_t BrokerState::generate_next_broker_req() const {
    return acked_req_id_ + pending_reqs_.size() + 1;
}

uint64_t BrokerState::last_acked_req() const {
    return acked_req_id_;
}

std::unordered_map<uint64_t, uint64_t>& BrokerState::client_acked_req_ids() {
    return client_acked_req_ids_;
}

void BrokerState::apply_entry(const Entry& entry) {
    switch(entry.type()){
        case Entry::Type::MSG: {
            auto str = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(entry.data());
            log(LogLevel::INFO, "Message: "+str);
            break;
        }
        case Entry::Type::JOIN: {
            auto bd = std::get<static_cast<uint8_t>(Entry::Type::JOIN)>(entry.data());
            log(LogLevel::INFO, "UUID: "+std::to_string(bd.uuid())+" Joined with addr/port: "+bd.address()+"/"+std::to_string(bd.port()));
            broker_map().add(bd.uuid(), bd);
            break;
        }
        case Entry::Type::LEAVE: {
            auto uuid = std::get<static_cast<uint8_t>(Entry::Type::LEAVE)>(entry.data());
            log(LogLevel::INFO, "UUID: "+std::to_string(uuid)+" Left");
            broker_map().remove(uuid);
            break;
        }
    }
}

void BrokerState::log(LogLevel::Level lvl, std::string_view msg) const {
    Logger::get_or().log(lvl, msg, name());
}

void BrokerState::on_clientconnreq(const ClientConnectionRequestMessage& msg) {
    auto uuid = client_map_.next_uuid();
    auto bd = NetDescriptor(uuid, msg.sender().address().to_string(), msg.sender().port()); 
    client_map_.add(uuid, bd);
    last_client_keepalive_[uuid] = std::chrono::steady_clock::now();
    client_acked_req_ids_[uuid] = 0;
};

void BrokerState::on_clientkeepalive(const ClientKeepAliveMessage& msg) {
    auto client_it = client_map_.fetch(msg.client_uuid());
    if(!client_it.has_value()) {
        log(LogLevel::WARN, "received keep alive from non-existant uuid: "+std::to_string(client_it->uuid()));
        return;
    }
    auto latest_ack = client_acked_req_ids().find(msg.client_uuid())->second;
    if(msg.oldest_req() < latest_ack) { 
        log(LogLevel::INFO, "Sent client uuid: "+std::to_string(client_it->uuid())+" a cumulative ack to request id: "+std::to_string(latest_ack));
        broker().send_to(client_it.value(), client::SendRequestAckMessage(latest_ack, true));
    }
    if(msg.latest_index() < log().latest_committed()) {
        auto log_copy = log().get_all_since(msg.latest_index());
        std::vector<client::ClientEntry> copy(log_copy.size());
        for(std::size_t i = 0; i < log_copy.size(); i++) {
            std::optional<ChatMessage> data = std::nullopt;
            if(log_copy[i].type()==Entry::Type::MSG) {
                data = std::get<(uint8_t) Entry::Type::MSG>(log_copy[i].data());
            }
            copy.emplace_back(log_copy[i].epoch(), log_copy[i].index(), data);
        }
        broker().send_to(client_it.value(), client::CommittedSinceMessage(log().latest_log_index(), std::move(copy)));
    }
}

void BrokerState::on_clientdisconnect(const ClientDisconnectionRequestMessage& msg) {
    log(LogLevel::INFO, "Client uuid: "+std::to_string(msg.client_uuid())+" gracefully disconnected.");
    disconnect_client(msg.client_uuid());
}

void BrokerState::reset_liveness_timestamp(uint64_t client_uuid) {
    if(!client_map_.fetch(client_uuid).has_value()) return;
    last_client_keepalive_[client_uuid] = std::chrono::steady_clock::now();
}

void BrokerState::disconnect_client(uint64_t client_uuid) {
    last_client_keepalive_.erase(client_uuid);
    client_map_.remove(client_uuid);
    client_acked_req_ids_.erase(client_uuid);   
}

void BrokerState::client_liveness_cb() {
    auto now = std::chrono::steady_clock::now();
    auto timeout = BrokerConfig::get().worker_liveness_timeout();

    // Check clients
    std::vector<uint64_t> dead_clients;
    for (const auto& [uuid, last_ack] : last_client_keepalive_) {
        if (now - last_ack > timeout) {
            dead_clients.push_back(uuid);
        }
    }
    for (uint64_t uuid : dead_clients) {
        this->log(LogLevel::WARN, "Client uuid=" + std::to_string(uuid) + " timed out (no ack for " 
            + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(timeout).count()) + "ms), removing from map");
        disconnect_client(uuid);
    }

    client_liveness_timer_.expires_after(timeout);
    client_liveness_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        client_liveness_cb();
    });
}

BrokerState::~BrokerState() {
    client_liveness_timer_.cancel();
}

}