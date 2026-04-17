#include "voter_state.hpp"
#include "candidate_state.hpp"
#include "utils/logger.hpp"
#include "protocol/broker_message.hpp"
#include "state/broker_state.hpp"
#include "state/worker_state.hpp"

#include "i_broker.hpp"
#include "config/broker_config.hpp"

#include <random>

namespace chat::broker {

VoterState::VoterState(BrokerState&& base, uint64_t voted, uint64_t term, uint64_t voted_epoch, uint64_t voted_index, std::deque<NewChatMessage> to_send)
: BrokerState(std::move(base))
, queue_(to_send)
, voted_(voted)
, term_(term)
, voted_epoch_(voted_epoch)
, voted_index_(voted_index)
, election_timer_(broker().ctx())
{
    reset_election_timer();
}

void VoterState::on_logappend(const LogAppendMessage& msg) {
    auto queued = std::move(queue_);
    auto& b = broker();

    auto new_state = std::make_unique<WorkerState>(std::move(*this), msg.leader_uuid(), msg.current_epoch());
    b.transition(std::move(new_state));

    // FIXME: Questa riga causa un crash/reset (Use-After-Move). 
    // Lo stato è già stato mosso nel nuovo WorkerState (tramite std::move(*this) poco sopra), 
    // quindi la broker_map() attuale è vuota e la fetch fallisce sistematicamente.
    auto leader_desc = broker_map().fetch(msg.leader_uuid());
    if(!leader_desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    broker().send_to(leader_desc.value(), msg);
    for(auto& ref : queue_) {
        broker().send_to(leader_desc.value(), ref);
    }
}

void VoterState::on_logcommit(const LogCommitMessage& msg) {
    auto queued = std::move(queue_);
    auto& b = broker();

    auto new_state = std::make_unique<WorkerState>(std::move(*this), msg.leader_uuid(), msg.epoch());
    b.transition(std::move(new_state));

    // FIXME: Questa riga causa un crash/reset (Use-After-Move). 
    // Lo stato è già stato mosso nel nuovo WorkerState (tramite std::move(*this) poco sopra), 
    // quindi la broker_map() attuale è vuota e la fetch fallisce sistematicamente.
    auto leader_desc = broker_map().fetch(msg.leader_uuid());
    if(!leader_desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    broker().send_to(leader_desc.value(), msg);
    for(auto& ref : queue_) {
        broker().send_to(leader_desc.value(), ref);
    }
}

void VoterState::on_retransmit(const RetransmitMessage& msg) {
    for(auto ref : msg.retransmitted()) {
        if(ref.index() <= log().latest_log_index()) continue;
        log().append_message(ref);
    }
}

void VoterState::on_newmessage(const NewChatMessage& msg) {
    queue_.emplace_back(msg);
}

void VoterState::on_requestvote(const RequestVoteMessage& msg) {
    if(msg.term() <= term_) return;
    if(msg.log_index() < voted_index_) return;
    if(msg.log_index() == voted_index_ && msg.uuid() < voted_) return;

    voted_ = msg.uuid();
    term_ = msg.term();
    voted_epoch_ = msg.log_epoch();
    voted_index_ = msg.log_index();

    auto desc = broker_map().fetch(msg.uuid());
    if(!desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }

    broker().send_to(desc.value(), VoteAckMessage{broker().uuid(), term_});
    broker().send_to(desc.value(), RetransmitRequestMessage(broker().uuid(), log().latest_log_epoch(), log().latest_log_index()));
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
    this->log(LogLevel::INFO, "Election timeout, becoming candidate (term=" + std::to_string(term_ + 1) + ")");
    auto& b = broker();
    auto new_state = std::make_unique<CandidateState>(std::move(*this), term_ + 1, queue_);
    b.transition(std::move(new_state));
    auto msg = RequestVoteMessage(broker().uuid(), term_+1, log().latest_log_epoch(), log().latest_log_index());
    broker().send_broadcast(msg);
}

VoterState::~VoterState() {
    election_timer_.cancel();
}

} //namespace chat::broker