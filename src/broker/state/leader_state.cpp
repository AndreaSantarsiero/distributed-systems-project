#include "leader_state.hpp"

#include <boost/asio/error.hpp>
#include <boost/asio/ip/address_v4.hpp>
#include <iostream>
#include <vector>

#include "broker.hpp"
#include "state/init_state.hpp"
#include "config/broker_config.hpp"

namespace chat::broker {

LeaderState::LeaderState(BrokerState&& base, uint64_t epoch, bool quiescent)
: BrokerState(std::move(base))
, epoch_(epoch)
, quiescent_(quiescent)
, next_uuid_counter_(broker().uuid() + 1)
, append_timer_(broker().context())
, quiescent_discovery_timer_(broker().context())
{
    // Ensure leader is in its own broker map
    broker_map().add(broker().uuid(), BrokerDescriptor(broker().uuid(), "", 0));

    this->log(LogLevel::DEBUG, "LeaderState initialized (epoch=" + std::to_string(epoch_) + ", quiescent=" + std::to_string(quiescent_) + ")");

    if (!quiescent_) {
        start_append_broadcast();
    } else {
        start_quiescent_discovery();
    }
}

uint64_t LeaderState::generate_uuid() {
    return next_uuid_counter_++;
}

void LeaderState::on_discovery(const DiscoveryMessage& msg) {
    (void) msg;
    uint64_t new_uuid = generate_uuid();
    auto sender = broker().last_sender();

    std::vector<BrokerDescriptor> descriptors;
    for(const auto& pair : broker_map().entries()) {
        descriptors.push_back(pair.second);
    }
    
    this->log(LogLevel::DEBUG, "Responding to DiscoveryMessage from " + sender.address().to_string() + ":" + std::to_string(sender.port()) + " assigning uuid=" + std::to_string(new_uuid));
    broker().send_to_endpoint(sender, BrokerMapMessage{new_uuid, broker().uuid(), std::move(descriptors)});
    pending_joins_[new_uuid] = sender;
}

void LeaderState::on_mapack(const MapAckMessage& msg) {
    auto it = pending_joins_.find(msg.uuid());
    if (it != pending_joins_.end()) {
        auto sender = it->second;
        pending_joins_.erase(it);

        epoch_++;
        current_commit_index_ = std::nullopt;
        match_index_.clear();
        
        BrokerDescriptor new_bd{msg.uuid(), sender.address().to_string(), sender.port()};
        broker_map().add(msg.uuid(), new_bd);
        
        this->log(LogLevel::INFO, "New broker joined map: uuid=" + std::to_string(msg.uuid()) + " from " + sender.address().to_string());
        broker().send_broadcast(BrokerJoinMessage{msg.uuid(), sender.address().to_string(), sender.port()});
        check_quorum();
    }
}

void LeaderState::on_leave(const BrokerLeaveMessage& msg) {
    broker_map().remove(msg.uuid());
    match_index_.erase(msg.uuid());
    epoch_++;
    current_commit_index_ = std::nullopt;
    
    this->log(LogLevel::INFO, "Broker left map: uuid=" + std::to_string(msg.uuid()));
    broker().send_broadcast(msg);
    if (broker_map().size() < BrokerConfig::get().min_brokers_for_operation()) {
        enter_quiescence();
    }
}

void LeaderState::on_newmessage(const NewChatMessage& msg) {
    if (quiescent_) return;
    auto my_epoch = chat().current_epoch();
    auto my_index = chat().latest_index(my_epoch);
    chat().append_message(my_epoch, my_index, msg.msg());
}

void LeaderState::on_logack(const LogAckMessage& msg) {
    if (quiescent_) return;
    
    if (msg.epoch() == epoch_) {
        match_index_[msg.uuid()] = msg.index();
        
        // Find highest index replicated to majority
        uint64_t new_commit = current_commit_index_.value_or(0);
        bool commit_advanced = false;
        
        auto highest_idx = chat().latest_index(epoch_);
        if (highest_idx > 0) {
            for (uint64_t idx = highest_idx - 1; ; idx--) {
                if (current_commit_index_ && idx <= *current_commit_index_) break;
                size_t count = 1; // 1 for the leader itself
                for (const auto& pair : match_index_) {
                    if (pair.second >= idx) count++;
                }
                if (count >= majority(broker_map().size())) {
                    new_commit = idx;
                    commit_advanced = true;
                    break;
                }
                if (idx == 0) break;
            }
        }
        
        if (commit_advanced || !current_commit_index_) {
            current_commit_index_ = new_commit;
            for (const auto& pair : match_index_) {
                if (pair.second >= new_commit) {
                    auto dest = broker_map().fetch(pair.first);
                    if (dest) broker().send_to(*dest, LogCommitMessage{broker().uuid(), epoch_, new_commit});
                }
            }
        } else if (current_commit_index_ && msg.index() <= *current_commit_index_) {
            auto dest = broker_map().fetch(msg.uuid());
            if (dest) broker().send_to(*dest, LogCommitMessage{broker().uuid(), epoch_, *current_commit_index_});
        }
    }
}

void LeaderState::on_retransmitreq(const RetransmitRequestMessage& msg) {
    auto dest = broker_map().fetch(msg.uuid());
    if (dest) {
        auto entries = chat().get_all_since(msg.epoch(), msg.index());
        broker().send_to(*dest, RetransmitMessage{broker().uuid(), std::move(entries)});
    }
}

void LeaderState::start_quiescent_discovery() {
    broker().send_broadcast(DiscoveryMessage{});

    quiescent_discovery_timer_.expires_after(BrokerConfig::get().leader_quiescent_discovery_t());
    quiescent_discovery_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        start_quiescent_discovery();
    });
}

void LeaderState::on_map(const BrokerMapMessage& msg) {
    (void) msg;
    auto sender = broker().last_sender();
    if (should_yield_to(sender)) {
        this->log(LogLevel::INFO, "Yielding leadership to another leader responding to discovery from " + sender.address().to_string());
        restart_as_init();
    } else {
        this->log(LogLevel::DEBUG, "Ignored BrokerMapMessage from inferior leader: " + sender.address().to_string());
    }
}

void LeaderState::on_logappend(const LogAppendMessage& msg) {
    (void) msg;
    auto sender = broker().last_sender();
    if (sender == broker().local_endpoint()) return;
    if (should_yield_to(sender)) {
        this->log(LogLevel::INFO, "Yielding leadership to another operating leader from " + sender.address().to_string());
        restart_as_init();
    } else {
        this->log(LogLevel::DEBUG, "Ignored LogAppendMessage from inferior leader: " + sender.address().to_string());
    }
}

bool LeaderState::should_yield_to(const boost::asio::ip::udp::endpoint& other) const {
    auto mine = broker().local_endpoint();
    uint32_t mine_ip = mine.address().to_v4().to_uint();
    uint32_t other_ip = other.address().to_v4().to_uint();
    if (other_ip != mine_ip) return other_ip > mine_ip;
    return other.port() > mine.port();
}

void LeaderState::restart_as_init() {
    append_timer_.cancel();
    quiescent_discovery_timer_.cancel();
    broker().set_uuid(0);
    auto& b = broker();
    b.transition(std::make_unique<InitBrokerState>(b));
}

void LeaderState::start_append_broadcast() {
    uint64_t start_idx = current_commit_index_ ? (*current_commit_index_ + 1) : 0;
    auto entries = chat().get_all_since(epoch_, start_idx);
    broker().send_broadcast(LogAppendMessage{broker().uuid(), epoch_, std::move(entries)});

    append_timer_.expires_after(BrokerConfig::get().leader_append_t());
    append_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        start_append_broadcast();
    });
}

void LeaderState::enter_quiescence() {
    this->log(LogLevel::INFO, "Quorum lost. Entering quiescence.");
    quiescent_ = true;
    append_timer_.cancel();
    start_quiescent_discovery();
}

void LeaderState::exit_quiescence_and_start_operation() {
    this->log(LogLevel::INFO, "Quorum achieved. Exiting quiescence and increasing epoch to " + std::to_string(epoch_ + 1));
    quiescent_ = false;
    epoch_++;
    quiescent_discovery_timer_.cancel();
    broker().send_broadcast(EndQuiescenceMessage{epoch_});
    start_append_broadcast();
}

void LeaderState::check_quorum() {
    if (quiescent_ && broker_map().size() >= BrokerConfig::get().min_brokers_for_operation()) {
        exit_quiescence_and_start_operation();
    }
}

LeaderState::~LeaderState() {
    append_timer_.cancel();
    quiescent_discovery_timer_.cancel();
}

}
