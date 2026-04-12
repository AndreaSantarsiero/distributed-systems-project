#include "worker_state.hpp"

#include <boost/asio/error.hpp>
#include <iostream>
#include <random>

#include "broker.hpp"
#include "utils/logger.hpp"
#include "state/candidate_state.hpp"
#include "state/voter_state.hpp"
#include "config/broker_config.hpp"

namespace chat::broker {

WorkerState::WorkerState(BrokerState&& base, uint64_t epoch)
: BrokerState(std::move(base))
, epoch_(epoch)
, leader_timeout_timer_(broker().context())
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
    this->log(LogLevel::INFO, "Initiating election for term " + std::to_string(epoch_ + 1));
    auto last_epoch = chat().current_epoch();
    auto last_index = chat().latest_index(last_epoch);
    broker().send_broadcast(RequestVoteMessage{broker().uuid(), epoch_ + 1, last_epoch, last_index});
    
    auto new_state = std::make_unique<CandidateState>(std::move(*this), epoch_ + 1);
    broker().transition(std::move(new_state));
}

void WorkerState::on_join(const BrokerJoinMessage& msg) {
    this->log(LogLevel::INFO, "Broker " + std::to_string(msg.uuid()) + " joined map");
    broker_map().add(msg.uuid(), BrokerDescriptor{msg.uuid(), msg.addr(), msg.port()});
    epoch_++;
}

void WorkerState::on_leave(const BrokerLeaveMessage& msg) {
    this->log(LogLevel::INFO, "Broker " + std::to_string(msg.uuid()) + " left map");
    broker_map().remove(msg.uuid());
    epoch_++;
    if (broker_map().size() < BrokerConfig::get().min_brokers_for_operation()) {
        enter_quiescence();
    }
}

void WorkerState::enter_quiescence() {
    this->log(LogLevel::INFO, "Lost quorum. Entering quiescence");
    quiescent_ = true;
    leader_uuid_ = std::nullopt;
    leader_timeout_timer_.cancel();
}

void WorkerState::on_endquiescence(const EndQuiescenceMessage& msg) {
    quiescent_ = false;
    epoch_ = msg.epoch();
    reset_leader_timeout();
}

void WorkerState::on_logappend(const LogAppendMessage& msg) {
    reset_leader_timeout();
    epoch_ = msg.current_epoch();
    leader_uuid_ = msg.leader_uuid();

    if (msg.to_append().empty()) {
        // Heartbeat ack: no entries to append, but confirm liveness to leader
        if (leader_uuid_.has_value()) {
            auto dest = broker_map().fetch(*leader_uuid_);
            if (dest) {
                auto ep = chat().current_epoch();
                auto idx = chat().latest_index(ep);
                broker().send_to(*dest, LogAckMessage{broker().uuid(), ep, idx});
            }
        }
        return;
    }

    bool out_of_sync = false;
    for (const auto& entry : msg.to_append()) {
        auto status = chat().append_message(entry.epoch(), entry.index(), entry.msg());
        if (status == ChatStatus::OUT_OF_SEQUENCE) {
            out_of_sync = true;
            break;
        } else {
            auto dest = broker_map().fetch(*leader_uuid_);
            if (dest) broker().send_to(*dest, LogAckMessage{broker().uuid(), entry.epoch(), entry.index()});
        }
    }

    if (out_of_sync) {
        auto ep = chat().current_epoch();
        auto idx = chat().latest_index(ep);
        auto dest = broker_map().fetch(*leader_uuid_);
        if (dest) broker().send_to(*dest, RetransmitRequestMessage{broker().uuid(), ep, idx});
    }
}

void WorkerState::on_logcommit(const LogCommitMessage& msg) {
    leader_uuid_ = msg.leader_uuid();
    //TODO: commit entry at (epoch, index) -- apply to chat state
    //TODO: if missing previous entries, send RetransmitRequestMessage
    (void) msg;
}

void WorkerState::on_retransmit(const RetransmitMessage& msg) {
    leader_uuid_ = msg.leader_uuid();
    for (const auto& entry : msg.retransmitted()) {
        auto status = chat().append_message(entry.epoch(), entry.index(), entry.msg());
        if (status == ChatStatus::OK && leader_uuid_.has_value()) {
            auto dest = broker_map().fetch(*leader_uuid_);
            if (dest) broker().send_to(*dest, LogAckMessage{broker().uuid(), entry.epoch(), entry.index()});
        }
    }
}

void WorkerState::on_newmessage(const NewChatMessage& msg) {
    if (quiescent_) return;
    if (leader_uuid_.has_value()) {
        auto dest = broker_map().fetch(*leader_uuid_);
        if (dest) broker().send_to(*dest, msg);
    } else {
        this->log(LogLevel::WARN, "Dropped new message, leader unknown");
    }
}

void WorkerState::on_requestvote(const RequestVoteMessage& msg) {
    if (quiescent_) return;
    if (msg.term() <= epoch_) return;

    auto my_epoch = chat().current_epoch();
    auto my_index = chat().latest_index(my_epoch);
    bool vote = false;

    if (msg.log_epoch() > my_epoch) {
        vote = true;
    } else if (msg.log_epoch() == my_epoch) {
        if (msg.log_index() > my_index) {
            vote = true;
        } else if (msg.log_index() == my_index) {
            if (msg.uuid() > broker().uuid()) {
                vote = true;
            }
        }
    }

    if (vote) {
        this->log(LogLevel::INFO, "Voting for candidate " + std::to_string(msg.uuid()) + " in term " + std::to_string(msg.term()));
        broker().send_broadcast(VoteAckMessage{broker().uuid(), msg.term()});
        auto new_state = std::make_unique<VoterState>(
            std::move(*this), msg.uuid(), msg.term(), msg.log_epoch(), msg.log_index()
        );
        broker().transition(std::move(new_state));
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
    this->log(LogLevel::DEBUG, "Ignored BrokerMapMessage (we are already a worker)");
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
