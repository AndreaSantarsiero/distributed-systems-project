#include "worker_state.hpp"

#include <boost/asio/error.hpp>
#include <random>

#include "broker.hpp"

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
        TIMEOUT_MIN.count(), TIMEOUT_MAX.count());

    leader_timeout_timer_.expires_after(std::chrono::milliseconds(dist(rng)));
    leader_timeout_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        on_leader_timeout();
    });
}

void WorkerState::on_leader_timeout() {
    initiate_election();
}

void WorkerState::initiate_election() {
    //TODO: broadcast RequestVoteMessage{broker().uuid(), epoch_+1, last_log_epoch, last_log_index}
    //TODO: transition to an ElectionState or handle election within WorkerState
}

void WorkerState::on_join(const BrokerJoinMessage& msg) {
    //TODO: add new broker to broker_map()
    //TODO: increment epoch_
    (void) msg;
}

void WorkerState::on_leave(const BrokerLeaveMessage& msg) {
    //TODO: remove broker from broker_map()
    //TODO: increment epoch_
    //TODO: if broker_map().size() < MIN_BROKERS_FOR_OPERATION -> handle quiescence
    (void) msg;
}

void WorkerState::on_endquiescence(const EndQuiescenceMessage& msg) {
    epoch_ = msg.epoch();
    reset_leader_timeout();
}

void WorkerState::on_logappend(const LogAppendMessage& msg) {
    reset_leader_timeout();
    //TODO: append new entries to local log
    //TODO: send LogAckMessage for each new entry
    (void) msg;
}

void WorkerState::on_logcommit(const LogCommitMessage& msg) {
    //TODO: commit entry at (epoch, index) -- apply to chat state
    //TODO: if missing previous entries, send RetransmitRequestMessage
    (void) msg;
}

void WorkerState::on_retransmit(const RetransmitMessage& msg) {
    //TODO: append retransmitted entries to local log
    (void) msg;
}

void WorkerState::on_newmessage(const NewChatMessage& msg) {
    //TODO: forward to leader using send_to
    (void) msg;
}

void WorkerState::on_requestvote(const RequestVoteMessage& msg) {
    //TODO: compare log index, decide whether to vote or start own election
    (void) msg;
}

void WorkerState::on_voteack(const VoteAckMessage& msg) {
    //TODO: count votes, if majority -> transition to LeaderState
    (void) msg;
}

void WorkerState::on_discovery(const DiscoveryMessage& msg) {
    (void) msg;
    // Workers ignore discovery -- only the leader responds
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
