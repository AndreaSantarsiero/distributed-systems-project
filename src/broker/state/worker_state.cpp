#include "worker_state.hpp"

#include <boost/asio/error.hpp>
#include <cstdint>
#include <random>
#include <string>

#include "broker.hpp"
#include "protocol/broker_message.hpp"
#include "utils/logger.hpp"
#include "state/candidate_state.hpp"
#include "state/voter_state.hpp"
#include "config/broker_config.hpp"

namespace chat::broker {

WorkerState::WorkerState(BrokerState&& base, uint64_t leader, uint64_t epoch)
: BrokerState(std::move(base)),
leader_uuid_(leader),
current_epoch_(epoch),
leader_timeout_timer_(broker().context())
{
    reset_leader_timeout();
}

void WorkerState::reset_leader_timeout() {
    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<long> dist(
        BrokerConfig::get().election_timeout_min().count(), BrokerConfig::get().election_timeout_max().count());

    leader_timeout_timer_.expires_after(std::chrono::milliseconds(dist(rng)));
    leader_timeout_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        on_leader_timeout();
    });
}

void WorkerState::on_leader_timeout() {
    if (quiescent_) return;
    initiate_election();
}

void WorkerState::initiate_election() {
    this->log(LogLevel::INFO, "Initiating election for term " + std::to_string(current_epoch_ + 1));
    auto last_epoch = log().current_epoch();
    auto last_index = log().latest_index(last_epoch);
    broker().send_broadcast(RequestVoteMessage{broker().uuid(), current_epoch_ + 1, last_epoch, last_index});
    
    auto new_state = std::make_unique<CandidateState>(std::move(*this), current_epoch_ + 1);
    broker().transition(std::move(new_state));
}

void WorkerState::on_leave(const BrokerLeaveMessage& msg) {
    this->log(LogLevel::INFO, "Broker " + std::to_string(msg.uuid()) + " gracefully left, sending to leader!");
    auto leader_desc = broker_map().fetch(leader_uuid_);
    if(!leader_desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    broker().send_to(leader_desc.value(), msg);
}

void WorkerState::enter_quiescence() {
    this->log(LogLevel::INFO, "Lost quorum. Entering quiescence");
    quiescent_ = true;
}

void WorkerState::on_endquiescence(const EndQuiescenceMessage& msg) {
    quiescent_ = false;
    log().new_epoch(msg.epoch());
    reset_leader_timeout();
}

void WorkerState::on_logappend(const LogAppendMessage& msg) {
    reset_leader_timeout();
    if(msg.current_epoch() < current_epoch_) return;
    if(msg.current_epoch() > current_epoch_) {
        log(LogLevel::ERROR, "Received log append from higher epoch");
        current_epoch_ = msg.current_epoch();
    } else if(msg.leader_uuid() != leader_uuid_) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    } 

    auto leader_desc = broker_map().fetch(leader_uuid_);
    if(!leader_desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    //Heartbeat ack
    if (msg.to_append().empty()) {
        log(LogLevel::DEBUG, "Sending heartbeat ack!");
        broker().send_to(leader_desc.value(), LogAckMessage{broker().uuid(), UINT64_MAX, UINT64_MAX});
        return;
    }

    for(auto& ref : msg.to_append()) {
        broker().send_to(leader_desc.value(), LogAckMessage(broker().uuid(), ref.epoch(), ref.index()));
        if(to_commit_.find(ref.epoch()) != to_commit_.end() && to_commit_[ref.epoch()].find(ref.index()) != to_commit_[ref.epoch()].end()) {
            continue;
        }
        log(LogLevel::INFO, "Appended message ("+std::to_string(ref.epoch())+","+std::to_string(ref.index())+") to log");
        to_commit_[ref.epoch()][ref.index()] = ref;
    }

    //FIXME
    // bool out_of_sync = false;
    // for (const auto& entry : msg.to_append()) {
    //     auto status = log().append_message(entry);
    //     if (status == LogStatus::OUT_OF_SEQUENCE) {
    //         out_of_sync = true;
    //         break;
    //     } else {
    //         auto dest = broker_map().fetch(*leader_uuid_);
    //         if (dest) broker().send_to(*dest, LogAckMessage{broker().uuid(), entry.epoch(), entry.index()});
    //     }
    // }

    // if (out_of_sync) {
    //     auto ep = log().current_epoch();
    //     auto idx = log().latest_index(ep);
    //     auto dest = broker_map().fetch(*leader_uuid_);
    //     if (dest) broker().send_to(*dest, RetransmitRequestMessage{broker().uuid(), ep, idx});
    // }
}

void WorkerState::on_logcommit(const LogCommitMessage& msg) {
    if(msg.epoch() > current_epoch_) {
        log(LogLevel::ERROR, "Received log commit from higher epoch");
        current_epoch_ = msg.epoch();
    } else if(msg.leader_uuid() != leader_uuid_) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    } 
    bool missing = false;
    std::vector<std::pair<uint64_t, uint64_t>> to_remove;
    for(auto& [epoch, epoch_pending] : to_commit_) {
        if(epoch > msg.epoch() || missing) break;
        for(auto& [index, entry] : epoch_pending) {
            if(epoch == msg.epoch() && index > msg.index()) break;
            auto res = log().append_message(entry);
            if(res == LogStatus::OUT_OF_SEQUENCE) {
                missing = true;
                break;
            }
            apply_entry(entry);
            to_remove.push_back(std::pair(epoch,index));
        }
    }
    for(auto& [e, i] : to_remove) {
        auto it = to_commit_.find(e);
        if(it == to_commit_.end()) break;
        auto it_entry = to_commit_[e].find(i);
        if(it_entry == to_commit_[e].end()) break;
        it->second.erase(it_entry);
        if(it->second.empty()){
            to_commit_.erase(it);
        }
    }
    if(log().latest_log_epoch() < msg.epoch() || (log().latest_log_epoch() == msg.epoch() && log().latest_log_index() < msg.index())) {
        auto dest = broker_map().fetch(leader_uuid_);
        if(!dest.has_value()) {
            log(LogLevel::ERROR, "Broker map out of sync, resetting!");
            broker().reset();
            return;
        }
        broker().send_to(dest.value(), RetransmitRequestMessage(broker().uuid(), log().latest_log_epoch(), log().latest_log_index()));
    }
}

void WorkerState::on_retransmit(const RetransmitMessage& msg) {
    if(msg.leader_uuid() != leader_uuid_) {
        log(LogLevel::INFO, "Received invalid retransmit message, ignoring");
        return;    
    } 
    for (auto entry : msg.retransmitted()) {
        auto status = log().append_message(entry);
        if (status == LogStatus::OUT_OF_SEQUENCE) continue;
        apply_entry(entry);
        auto dest = broker_map().fetch(leader_uuid_);
        if(!dest.has_value()) {
            log(LogLevel::ERROR, "Broker map out of sync, resetting!");
            broker().reset();
            return;
        }
        broker().send_to(dest.value(), LogAckMessage{broker().uuid(), entry.epoch(), entry.index()});
    }
}

void WorkerState::on_newmessage(const NewChatMessage& msg) {
    if (quiescent_) return;
    auto dest = broker_map().fetch(leader_uuid_);
    if(!dest.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    broker().send_to(dest.value(), msg);
}

void WorkerState::on_requestvote(const RequestVoteMessage& msg) {
    if (quiescent_) return;
    if (msg.term() <= current_epoch_) return;

    auto my_log_epoch = log().current_epoch();
    auto my_log_index = log().latest_index(my_log_epoch);
    bool vote = false;

    if (msg.log_epoch() > my_log_epoch) {
        vote = true;
    } else if (msg.log_epoch() == my_log_epoch) {
        if (msg.log_index() > my_log_index) {
            vote = true;
        } else if (msg.log_index() == my_log_index) {
            if (msg.uuid() > broker().uuid()) {
                vote = true;
            }
        }
    }

    if (vote) {
        this->log(LogLevel::INFO, "Voting for candidate " + std::to_string(msg.uuid()) + " in term " + std::to_string(msg.term()));
        auto new_state = std::make_unique<VoterState>(
            std::move(*this), msg.uuid(), msg.term(), msg.log_epoch(), msg.log_index()
        );
        broker().transition(std::move(new_state));
        broker().send_broadcast(VoteAckMessage{broker().uuid(), msg.term()});
    } else {
        this->log(LogLevel::INFO, "Received a vote request from an inferior candidate, becoming candidate for term: " + std::to_string(msg.term()+1));
        auto new_state = std::make_unique<CandidateState>(std::move(*this), msg.term()+1);
        broker().transition(std::move(new_state));
        broker().send_broadcast(RequestVoteMessage(broker().uuid(), msg.term()+1, my_log_epoch, my_log_index));
    }
}

void WorkerState::on_voteack(const VoteAckMessage& msg) {
    (void) msg;
    // Ignored, worker is not a candidate
}

void WorkerState::on_discovery(const DiscoveryMessage& msg) {
    (void) msg;
    // Workers ignore discovery, only the leader responds
}

void WorkerState::on_logack(const LogAckMessage& msg) {
    (void) msg;
    // Ignored, we are not the leader
}

void WorkerState::on_retransmitreq(const RetransmitRequestMessage& msg) {
    (void) msg;
    // Ignored, we are not the leader
}

void WorkerState::on_map(const BrokerMapMessage& msg) {
    (void) msg;
    // Ignored, we already have a map/are part of network
}

void WorkerState::on_mapack(const MapAckMessage& msg) {
    (void) msg;
    // Ignored, we are not the leader
}

WorkerState::~WorkerState() {
    leader_timeout_timer_.cancel();
}

}
