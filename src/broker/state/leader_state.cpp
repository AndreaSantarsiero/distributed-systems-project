#include "leader_state.hpp"

#include <boost/asio/error.hpp>
#include <boost/asio/ip/address_v4.hpp>
#include <string>
#include <vector>

#include "broker.hpp"
#include "protocol/broker_message.hpp"
#include "config/broker_config.hpp"

namespace chat::broker {

LeaderState::LeaderState(BrokerState&& base, uint64_t epoch, bool quiescent)
: BrokerState(std::move(base)), 
epoch_(epoch),
quiescent_(quiescent), 
next_uuid_counter_(broker().uuid() + 1),
append_timer_(broker().context()),
quiescent_discovery_timer_(broker().context()), 
liveness_timer_(broker().context())
{
    // Ensure leader is in its own broker map
    broker_map().add(broker().uuid(), BrokerDescriptor(broker().uuid(), "", 0));
    this->log(LogLevel::DEBUG, "LeaderState initialized (epoch=" + std::to_string(epoch_) + ", quiescent=" + std::to_string(quiescent_) + ")");

    if (!quiescent_) {
        start_append_broadcast();
        start_liveness_check();
    } else {
        start_quiescent_discovery();
    }
}

void LeaderState::on_discovery(const DiscoveryMessage& msg) {
    uint64_t new_uuid = generate_uuid();
    auto sender = msg.sender();

    std::vector<BrokerDescriptor> descriptors;
    for(const auto& pair : broker_map().entries()) {
        descriptors.push_back(pair.second);
    }
    
    this->log(LogLevel::INFO, "Responding to DiscoveryMessage from " + sender.address().to_string() + ":" + std::to_string(sender.port()) + " assigning uuid=" + std::to_string(new_uuid));
    broker().send_to_endpoint(sender, BrokerMapMessage{new_uuid, broker().uuid(), std::move(descriptors)});
    pending_joins_[new_uuid] = PendingJoin{sender, std::chrono::steady_clock::now()};
}

void LeaderState::on_mapack(const MapAckMessage& msg) {
    auto it = pending_joins_.find(msg.uuid());
    if(it == pending_joins_.end()) { return; }

    auto sender = it->second.endpoint;
    pending_joins_.erase(it);

    epoch_++;
    current_commit_index_ = std::nullopt;
    match_index_.clear();
    
    BrokerDescriptor new_bd{msg.uuid(), sender.address().to_string(), sender.port()};
    broker_map().add(msg.uuid(), new_bd);
    last_ack_time_[msg.uuid()] = std::chrono::steady_clock::now();
    
    this->log(LogLevel::INFO, "New broker joined map: uuid=" + std::to_string(msg.uuid()) + " from " + sender.address().to_string());
    //FIXME appendtolog with new log.
    broker().send_broadcast(BrokerJoinMessage{msg.uuid(), sender.address().to_string(), sender.port()});
    check_quorum();
}

void LeaderState::on_leave(const BrokerLeaveMessage& msg) {
    std::string str = "Graceful leave from broker " + std::to_string(msg.uuid());
    remove_broker(msg.uuid(), str);
    broker().send_broadcast(msg);
}

void LeaderState::on_logappend(const LogAppendMessage& msg) {
    if (msg.leader_uuid() == broker().uuid()) return;
    if (msg.current_epoch() > epoch_) {
        this->log(LogLevel::INFO, "Yielding leadership to another operating leader uuid: "+ std::to_string(msg.leader_uuid()));
        yield_leadership(msg.leader_uuid());
    } else {
        this->log(LogLevel::DEBUG, "Ignored stagnant LogAppendMessage");
    }
}

void LeaderState::on_logack(const LogAckMessage& msg) {
    if (quiescent_) {
        log(LogLevel::INFO, "Received stagnant ack");
        return;
    }
    //FIXME
    // Update liveness tracking
    last_ack_time_[msg.uuid()] = std::chrono::steady_clock::now();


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

void LeaderState::on_logcommit(const LogCommitMessage& msg) {
    if(msg.leader_uuid() == broker().uuid()) return;
    if(msg.epoch() > chat().current_epoch()) {
        this->log(LogLevel::INFO, "Yielding leadership to another operating leader uuid: "+ std::to_string(msg.leader_uuid()));
        yield_leadership(msg.leader_uuid());
    }
    //Drop message in any other case.
}

void LeaderState::on_newmessage(const NewChatMessage& msg) {
    if (quiescent_) return;
    auto my_epoch = chat().current_epoch();
    auto my_index = chat().latest_index(my_epoch);
    //FIXME put in temporary queue that gets propagated with logappend
    chat().append_message(my_epoch, my_index, msg.msg());
}

void LeaderState::on_retransmitreq(const RetransmitRequestMessage& msg) {
    auto dest = broker_map().fetch(msg.uuid());
    if (dest) {
        auto entries = chat().get_all_since(msg.epoch(), msg.index());
        if(entries.empty()) return;
        broker().send_to(*dest, RetransmitMessage{broker().uuid(), std::move(entries)});
    }
}

void LeaderState::on_retransmit(const RetransmitMessage& msg) {
    (void) msg;
    //Only way we receive this is if it's stagnant.
}

void LeaderState::on_voteack(const VoteAckMessage& msg) {
    (void) msg;
    //Only way we receive this is if it's stagnant.
}

void LeaderState::on_map(const BrokerMapMessage& msg) {
    (void) msg;
    //No maps are accepted from other leaders, 
    //If this happens it means that eventually we'll get a logappend that will invalidate either him or us.
}

void LeaderState::on_join(const BrokerJoinMessage& msg) {
    (void) msg;
    //Only way we receive this is if it's stagnant.
}

void LeaderState::on_endquiescence(const EndQuiescenceMessage& msg) {
    (void) msg;
    //Only way we receive this is if it's stagnant.
}

uint64_t LeaderState::generate_uuid() {
    return next_uuid_counter_++;
}

void LeaderState::start_quiescent_discovery() {
    broker().send_broadcast(DiscoveryMessage{});

    quiescent_discovery_timer_.expires_after(BrokerConfig::get().leader_quiescent_discovery_t());
    quiescent_discovery_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        start_quiescent_discovery();
    });
}

void LeaderState::start_liveness_check() {
    auto timeout = BrokerConfig::get().worker_liveness_timeout();
    liveness_timer_.expires_after(timeout);
    liveness_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        check_liveness();
        start_liveness_check();
    });
}

void LeaderState::check_liveness() {
    auto now = std::chrono::steady_clock::now();
    auto timeout = BrokerConfig::get().worker_liveness_timeout();
    
    // Check workers
    std::vector<uint64_t> dead_workers;
    for (const auto& [uuid, last_ack] : last_ack_time_) {
        if (uuid == broker().uuid()) continue; // skip self
        if (now - last_ack > timeout) {
            dead_workers.push_back(uuid);
        }
    }
    for (uint64_t uuid : dead_workers) {
        this->log(LogLevel::WARN, "Worker uuid=" + std::to_string(uuid) + " timed out (no ack for " 
            + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(timeout).count()) + "ms), removing from map");
        remove_broker(uuid, "liveness timeout");
        broker().send_broadcast(BrokerLeaveMessage{uuid});
    }
    
    // Clean up stale pending joins
    std::vector<uint64_t> stale_pending;
    for (const auto& [uuid, pending] : pending_joins_) {
        if (now - pending.created_at > timeout) {
            stale_pending.push_back(uuid);
        }
    }
    for (uint64_t uuid : stale_pending) {
        this->log(LogLevel::DEBUG, "Cleaning stale pending join for uuid=" + std::to_string(uuid));
        pending_joins_.erase(uuid);
    }
}

void LeaderState::remove_broker(uint64_t uuid, const std::string& reason) {
    broker_map().remove(uuid);
    match_index_.erase(uuid);
    last_ack_time_.erase(uuid);
    epoch_++;
    current_commit_index_ = std::nullopt;
    
    this->log(LogLevel::INFO, "Broker uuid=" + std::to_string(uuid) + " removed from map (" + reason + ")");
    if (broker_map().size() < BrokerConfig::get().min_brokers_for_operation()) {
        enter_quiescence();
    }
}

void LeaderState::restart_as_init() {
    append_timer_.cancel();
    quiescent_discovery_timer_.cancel();
    liveness_timer_.cancel();
    broker().reset();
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
    this->log(LogLevel::INFO, "Quorum not obtainable. Entering quiescence.");
    quiescent_ = true;
    append_timer_.cancel();
    liveness_timer_.cancel();
    start_quiescent_discovery();
}

void LeaderState::exit_quiescence_and_start_operation() {
    this->log(LogLevel::INFO, "Quorum achieved. Exiting quiescence and increasing epoch to " + std::to_string(epoch_ + 1));
    quiescent_ = false;
    epoch_++;
    quiescent_discovery_timer_.cancel();
    broker().send_broadcast(EndQuiescenceMessage{epoch_});
    start_append_broadcast();
    start_liveness_check();
}

void LeaderState::check_quorum() {
    if (quiescent_ && broker_map().size() >= BrokerConfig::get().min_brokers_for_operation()) {
        exit_quiescence_and_start_operation();
    }
}

LeaderState::~LeaderState() {
    append_timer_.cancel();
    quiescent_discovery_timer_.cancel();
    liveness_timer_.cancel();
}

} //namespace chat::broker
