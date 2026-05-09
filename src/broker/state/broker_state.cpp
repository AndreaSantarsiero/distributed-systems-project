#include "broker/state/broker_state.hpp"

#include "broker/i_broker.hpp"
#include "broker/config/broker_config.hpp"
#include "broker/network/network_map.hpp"

#include "common/log/client_entry.hpp"
#include "common/protocol/client_message.hpp"
#include "common/protocol/broker_message.hpp"
#include "common/utils/logger.hpp"

#include <boost/system/detail/error_code.hpp>
#include <chrono>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>

namespace chat::broker {

std::size_t majority(std::size_t how_many) {
    return how_many/2 + 1;
}

BrokerState::BrokerState(IBroker& broker) 
: broker_(broker)
, log_state_(LogState(0, 0))
, net_map_()
, quiescent_(true)
, client_map_()
, last_client_keepalive_()
, client_liveness_timer_(broker_.ctx()) {
    client_liveness_timer_.expires_after(BrokerConfig::get().worker_liveness_timeout());
    client_liveness_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        client_liveness_cb();
    });
}

BrokerState::BrokerState(BrokerState&& other)
: broker_(other.broker_) 
, log_state_(std::move(other.log_state_))
, net_map_(std::move(other.net_map_))
, quiescent_(std::move(other.quiescent_))
, pending_reqs_(std::move(other.pending_reqs_))
, index_to_req_(std::move(other.index_to_req_))
, breq_to_clientreq_(std::move(other.breq_to_clientreq_))
, acked_req_id_(std::move(other.acked_req_id_))
, client_map_(std::move(other.client_map_))
, client_req_status_(std::move(other.client_req_status_))
, last_client_keepalive_(std::move(other.last_client_keepalive_))
, client_liveness_timer_(std::move(other.client_liveness_timer_)) {
    client_liveness_timer_.cancel();
    client_liveness_timer_.expires_after(BrokerConfig::get().worker_liveness_timeout());
    client_liveness_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        client_liveness_cb();
    });
}

constexpr std::string BrokerState::name() const {
    return "BASE";
}

void BrokerState::log(LogLevel::Level lvl, std::string_view msg) const {
    Logger::get_or().log(lvl, msg, name());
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

void BrokerState::apply_entry(const Entry& entry) {
    switch(entry.type()){
        case Entry::Type::MSG: {
            auto msg = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(entry.data());
            auto sep = msg.message().find('\0');
            std::string text = (sep != std::string::npos) ? msg.message().substr(0, sep) : msg.message();
            std::string sender = (sep != std::string::npos) ? msg.message().substr(sep + 1) + "@" + std::to_string(msg.sender().first): "unknown";
            log(LogLevel::INFO, "Message from " + sender + ": " + text);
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

bool BrokerState::is_quiescent() const {
    return quiescent_;
}

void BrokerState::enter_quiescence() {
    if(quiescent_) this->log(LogLevel::INFO, "Was already quiescent!");
    else this->log(LogLevel::INFO, "Lost quorum. Entering quiescence");
    quiescent_ = true;
}

void BrokerState::leave_quiescence() {
    if(!quiescent_) this->log(LogLevel::INFO, "Was already not in quiescence");
    else this->log(LogLevel::INFO, "Restored quorum. Leaving quiescence");
    quiescent_ = false;
}

std::vector<SendReqMessage>& BrokerState::get_pending_requests() {
    return pending_reqs_;
}

void BrokerState::map_index_to_req(uint64_t index, uint64_t req_id) {
    if(req_id != acked_req_id_ + 1) {
        log(LogLevel::ERROR, "Attempted ack out of order index: "+std::to_string(index));
        return;
    }
    log(LogLevel::INFO, "Mapped broker request id: "+std::to_string(req_id)+" to log_index: "+std::to_string(index));
    index_to_req_[index] = req_id;
    acked_req_id_ = req_id;
}

void BrokerState::commit_request_id(uint64_t index) {
    if(!index_to_req_.contains(index)) {
        return;
    }
    auto breq = index_to_req_[index];
    auto& [client, client_req] = breq_to_clientreq_[breq];
    auto client_it = client_map_.fetch(client);
    auto [latest, how_many] =  client_req_status_[client];

    if(!client_it.has_value()) {
        log(LogLevel::WARN, "Committing req of disconnected client: "+std::to_string(client));
    }

    log(LogLevel::INFO, "Committed index: "+std::to_string(index)+" which corresponds to req id: "+std::to_string(client_req));

    index_to_req_.erase(index);
    breq_to_clientreq_.erase(breq);
    if (!pending_reqs_.empty())
        pending_reqs_.erase(pending_reqs_.begin());

    if(how_many > 1) {
        client_req_status_[client] = std::pair(client_req, how_many-1);
    } else if(!client_it.has_value()) {
        log(LogLevel::INFO, "Cleared last pending index for dead client: "+std::to_string(client)+", cleaning");
        client_req_status_.erase(client);
    } else {
        client_req_status_[client] = std::pair(client_req, 0);
    }

    if(client_it.has_value()) {
        broker().send_to(client_it.value(), client::SendRequestAckMessage(client_req, true));
    }
}    

uint64_t BrokerState::generate_next_broker_req() const {
    return acked_req_id_ + pending_reqs_.size() + 1;
}

uint64_t BrokerState::last_acked_req() const {
    return acked_req_id_;
}

BrokerMap& BrokerState::client_map() {
    return client_map_;
}

uint64_t BrokerState::store_client_request(const ClientSendRequestMessage& msg) {
    auto [latest_acked, how_many] = client_req_status_[msg.client_uuid()];
    auto client_desc = client_map_.fetch(msg.client_uuid()).value();
    if(msg.req_id() <= latest_acked) {
        log(LogLevel::DEBUG, "Received duplicate from client uuid: "+std::to_string(msg.client_uuid())+", sending cumulative ack");
        broker().send_to(client_desc, client::SendRequestAckMessage(latest_acked, true));
        return UINT64_MAX;
    } else if(msg.req_id() != latest_acked + how_many + 1) {
        log(LogLevel::INFO, "Received out of order request from client uuid: "+std::to_string(msg.client_uuid())+" (expecting: "+std::to_string(latest_acked + how_many + 1)+", req_id: "+std::to_string(msg.req_id())+"), dropped!");
        broker().send_to(client_desc, client::SendRequestAckMessage(latest_acked, true));
        return UINT64_MAX;
    } else {
        log(LogLevel::INFO, "Received request: "+std::to_string(msg.req_id())+" from client uuid: "+std::to_string(msg.client_uuid()));
    }
    auto id = generate_next_broker_req();
    pending_reqs_.emplace_back(broker().uuid(), id, acked_req_id_, ChatMessage(msg.msg(), broker().uuid(), msg.client_uuid()));
    breq_to_clientreq_[id] = std::pair(msg.client_uuid(), msg.req_id());
    client_req_status_[msg.client_uuid()].second++;
    return id;
}

void BrokerState::on_clientconnreq(const ClientConnectionRequestMessage& msg) {
    auto uuid = client_map_.next_uuid();
    auto bd = NetDescriptor(uuid, msg.sender().address().to_string(), msg.sender().port());
    client_map_.add(uuid, bd);
    client_req_status_[uuid] = std::pair(0, 0);
    log(LogLevel::INFO, "Client connected from: "+msg.sender().address().to_string()+":"+std::to_string(msg.sender().port())+", given uuid: "+std::to_string(uuid)+", total clients: "+std::to_string(client_map_.size()));
    broker().send_to_endpoint(msg.sender(), client::ConnectionAckMessage(broker().uuid(), uuid, log().latest_committed()));
    reset_liveness_timestamp(uuid);
};

void BrokerState::on_clientdisconnect(const ClientDisconnectionRequestMessage& msg) {
    if(!client_map_.fetch(msg.client_uuid()).has_value()) {
        log(LogLevel::WARN, "Invalid client uuid: "+std::to_string(msg.client_uuid())+" tried to disconnect.");
        return;
    }
    log(LogLevel::INFO, "Client uuid: "+std::to_string(msg.client_uuid())+" gracefully disconnected.");
    disconnect_client(msg.client_uuid());
}

void BrokerState::on_clientkeepalive(const ClientKeepAliveMessage& msg) {
    auto client_it = client_map_.fetch(msg.client_uuid());
    if(!client_it.has_value()) {
        log(LogLevel::WARN, "received keep alive from non-existant uuid: "+std::to_string(client_it->uuid()));
        return;
    }
    auto latest_ack = client_req_status_[msg.client_uuid()].first;
    reset_liveness_timestamp(msg.client_uuid());
    log(LogLevel::DEBUG, "Keep Alive received from client uuid: "+std::to_string(msg.client_uuid()));
    if(msg.oldest_req() > 0 && msg.oldest_req() <= latest_ack) {
        log(LogLevel::INFO, "Sent client uuid: "+std::to_string(client_it->uuid())+" a cumulative ack to request id: "+std::to_string(latest_ack));
        broker().send_to(client_it.value(), client::SendRequestAckMessage(latest_ack, true));
    }
    std::vector<client::ClientEntry> copy;
    if(msg.latest_index() < log().latest_committed()) {
        auto log_copy = log().get_all_since(msg.latest_index() + 1);
        copy.reserve(log_copy.size());
        for(std::size_t i = 0; i < log_copy.size(); i++) {
            std::optional<ChatMessage> data = std::nullopt;
            if(log_copy[i].type()==Entry::Type::MSG) {
                data = std::get<(uint8_t) Entry::Type::MSG>(log_copy[i].data());
            }
            copy.emplace_back(log_copy[i].epoch(), log_copy[i].index(), data);
        }
    }
    broker().send_to(client_it.value(), client::CommittedSinceMessage(log().latest_committed(), std::move(copy)));
}

void BrokerState::reset_liveness_timestamp(uint64_t client_uuid) {
    if(!client_map_.fetch(client_uuid).has_value()) {
        log(LogLevel::DEBUG, "Tried refreshing invalid client: "+std::to_string(client_uuid)+"'s timestamp");
        return;
    }
    last_client_keepalive_.insert_or_assign(client_uuid, std::chrono::steady_clock::now());
}

void BrokerState::disconnect_client(uint64_t client_uuid) {
    last_client_keepalive_.erase(client_uuid);
    client_map_.remove(client_uuid);
    if(client_req_status_[client_uuid].second == 0) {
        client_req_status_.erase(client_uuid);  
    } 
}

void BrokerState::client_liveness_cb() {
    auto now = std::chrono::steady_clock::now();
    auto timeout = BrokerConfig::get().worker_liveness_timeout();
    // Check clients
    std::vector<uint64_t> dead_clients;
    for (auto& [uuid, last_ka] : last_client_keepalive_) {
        std::chrono::duration elapsed = now - last_ka;
        log(LogLevel::DEBUG, "Client: "+std::to_string(uuid)+" current timeout: "+std::to_string(elapsed.count()/10000000)+"ms");
        if (now - last_ka > timeout) {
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