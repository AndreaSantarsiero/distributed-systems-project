#include "voter_state.hpp"
#include "candidate_state.hpp"
#include "utils/logger.hpp"
#include "protocol/broker_message.hpp"
#include "state/broker_state.hpp"
#include "state/worker_state.hpp"

#include "broker.hpp"
#include "config/broker_config.hpp"

#include <iostream>
#include <random>

namespace chat::broker {

VoterState::VoterState(BrokerState&& base, uint64_t voted, uint64_t term, uint64_t voted_epoch, uint64_t voted_index)
: BrokerState(std::move(base))
, voted_(voted)
, term_(term)
, voted_epoch_(voted_epoch)
, voted_index_(voted_index)
, election_timer_(broker().context())
{
    reset_election_timer();
}

VoterState::~VoterState() {
    election_timer_.cancel();
}

void VoterState::reset_election_timer() {
    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<long> dist(
        BrokerConfig::get().election_timeout_min().count(), BrokerConfig::get().election_timeout_max().count());

    election_timer_.expires_after(std::chrono::milliseconds(dist(rng)));
    election_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        on_election_timeout();
    });
}

void VoterState::on_election_timeout() {
    // the candidate we voted for never won -> start our own election
    Logger::get_or().log(LogLevel::INFO, "Election timeout, becoming candidate (term=" + std::to_string(term_ + 1) + ")");
    auto& b = broker();
    auto new_state = std::make_unique<CandidateState>(std::move(*this), term_ + 1);
    b.transition(std::move(new_state));
}

void VoterState::step_down_to_worker(uint64_t epoch) {
    auto queued = std::move(queue_);
    auto& b = broker();

    auto new_state = std::make_unique<WorkerState>(std::move(*this), epoch);
    b.transition(std::move(new_state));

    if (!queued.empty()) {
        Logger::get_or().log(LogLevel::WARN, "Stepped down to worker, dropped " + std::to_string(queued.size()) + " queued client messages");
    }
}

// the election winner is now leading -> step down to worker
void VoterState::on_logappend(const LogAppendMessage& msg) {
    step_down_to_worker(msg.current_epoch());
}

void VoterState::on_logcommit(const LogCommitMessage& msg) {
    step_down_to_worker(msg.epoch());
}

void VoterState::on_retransmit(const RetransmitMessage& msg) {
    auto& current = BrokerState::chat();
    for(const auto& ref : msg.retransmitted()) {
        if(ref.index() <= current.latest_index(ref.epoch())) continue;
        current.append_message(ref.epoch(), ref.index(), ref.msg());
    }
}

void VoterState::on_newmessage(const NewChatMessage& msg) {
    queue_.emplace_back(msg);
}

void VoterState::on_requestvote(const RequestVoteMessage& msg) {
    if(msg.term() <= term_) return;
    if(msg.log_epoch() < voted_epoch_) return;
    if(msg.log_index() < voted_index_) return;
    if(msg.uuid() < voted_) return;

    voted_ = msg.uuid();
    term_ = msg.term();
    voted_epoch_ = msg.log_epoch();
    voted_index_ = msg.log_index();

    broker().send_broadcast(VoteAckMessage{broker().uuid(), term_});
    reset_election_timer();
}

void VoterState::on_voteack(const VoteAckMessage& msg) {
    (void) msg;
    //I'm a voter, Receiving a vote ack means it was a past vote that I got beaten on.
}

void VoterState::on_retransmitreq(const RetransmitRequestMessage& msg) {
    (void) msg;
    //I'm a voter, I have no authority to reply to this, maybe I was the old leader.
}

void VoterState::on_logack(const LogAckMessage& msg) {
    (void) msg;
    //I'm a voter, I have no authority to reply to this, maybe I was the old leader.
}

void VoterState::on_join(const BrokerJoinMessage& msg) {
    (void) msg;
    //Discovery/Leaving/Quiescence is turned off during elections.
}

void VoterState::on_leave(const BrokerLeaveMessage& msg) {
    (void) msg;
    //Discovery/Leaving/Quiescence is turned off during elections.
}

void VoterState::on_discovery(const DiscoveryMessage& msg) {
    (void) msg;
    //Discovery/Leaving/Quiescence is turned off during elections.
}

void VoterState::on_endquiescence(const EndQuiescenceMessage& msg) {
    (void) msg;
    //Discovery/Leaving/Quiescence is turned off during elections.
}
void VoterState::on_mapack(const MapAckMessage& msg) {
    (void) msg;
    //I'm a voter, I have no authority to reply to this, maybe I was the old leader.
}
void VoterState::on_map(const BrokerMapMessage& msg) {
    (void) msg;
    //Discovery/Leaving/Quiescence is turned off during elections.
}

} //namespace chat::broker