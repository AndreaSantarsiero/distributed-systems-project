#include "broker/state/voter_state.hpp"
#include "broker/state/candidate_state.hpp"
#include "common/protocol/broker_message.hpp"
#include "common/protocol/client_message.hpp"
#include "common/utils/logger.hpp"
#include "broker/state/broker_state.hpp"
#include "broker/state/worker_state.hpp"

#include "broker/i_broker.hpp"
#include "broker/config/broker_config.hpp"

#include <random>
#include <string>

namespace chat::broker {

VoterState::VoterState(BrokerState&& base, uint64_t voted, uint64_t term, uint64_t voted_starting, uint64_t voted_index)
: BrokerState(std::move(base))
, voted_(voted)
, term_(term)
, voted_starting_(voted_starting)
, voted_index_(voted_index)
, ka_timer_(broker().ctx())
, election_timer_(broker().ctx())
{}

void VoterState::restart_timers() {
    BrokerState::restart_timers();
    reset_election_timer();
    keepalive_timer_cb();
}

void VoterState::stop_timers() {
    BrokerState::stop_timers();
    ka_timer_.cancel();
    election_timer_.cancel();
}

void VoterState::on_logappend(const LogAppendMessage& msg) {
    if(msg.current_epoch() <= term_) return;
    auto& b = broker();
    
    auto leader_desc = broker_map().fetch(msg.leader_uuid());
    if(!leader_desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    auto new_state = std::make_shared<WorkerState>(std::move(*this), msg.leader_uuid(), msg.current_epoch());
    b.transition(std::move(new_state));
}

void VoterState::on_logcommit(const LogCommitMessage& msg) {
    if(msg.epoch() <= term_) return;
    auto& b = broker();

    auto leader_desc = broker_map().fetch(msg.leader_uuid());
    if(!leader_desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    auto new_state = std::make_shared<WorkerState>(std::move(*this), msg.leader_uuid(), msg.epoch());
    b.transition(std::move(new_state));
}

void VoterState::on_retransmit(const RetransmitMessage& msg) {
    for(auto ref : msg.retransmitted()) {
        if(ref.index() <= log().latest_log_index()) continue;
        log().append_message(ref);
    }
}

void VoterState::on_requestvote(const RequestVoteMessage& msg) {
    if(msg.term() < term_) return;
    if(!is_better(log().latest_log_index(), msg.log_index(), msg.starting_index()) && msg.uuid() != voted_) {
        log(LogLevel::INFO, "Got request vote from: "+std::to_string(msg.uuid())+" with indexes: ("+std::to_string(log().starting_index())+","+std::to_string(log().latest_log_index())+") but was not good enough, dropping");
        return;
    }

    voted_ = msg.uuid();
    term_ = msg.term();
    voted_index_ = msg.log_index();

    auto desc = broker_map().fetch(msg.uuid());
    if(!desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }

    broker().send_to(desc.value(), VoteAckMessage{broker().uuid(), term_});
    broker().send_to(desc.value(), RetransmitRequestMessage(broker().uuid(), term_+1, log().latest_log_index()));
    reset_election_timer();
}

void VoterState::on_sendreq(const SendReqMessage& msg) {
    (void) msg;
    //Dropped
}

void VoterState::on_voteack(const VoteAckMessage& msg) {
    (void) msg;
    //I'm a voter, Receiving a vote ack means it was a past vote that I got beaten on.
}

void VoterState::on_electionkeepalive(const ElectionKeepAliveMessage& msg) {
    (void) msg;
    //I'm a voter, I don't need to track who's alive, ill trust the candidate.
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

void VoterState::on_map(const BrokerMapMessage& msg) {
    (void) msg;
    //Discovery/Leaving/Quiescence is turned off during elections.
}

void VoterState::on_clientsendreq(const ClientSendRequestMessage& msg) {
    auto client_it = client_map().fetch(msg.client_uuid());
    if(!client_it.has_value()) {
        log(LogLevel::WARN, "Received send request from invalid client uuid: "+std::to_string(msg.client_uuid())+", dropped");
        return;
    }
    reset_liveness_timestamp(msg.client_uuid());
    if(is_quiescent()) {
        broker().send_to(client_it.value(), client::SendRequestAckMessage(msg.req_id(), false));
        return;
    }
    store_client_request(msg);
}

bool VoterState::is_better(uint64_t my_index, uint64_t their_index, uint64_t their_starting) {
    if(my_index < their_index) return true;
    if(my_index == their_index && their_starting < voted_starting_) return true;
    return false;
}

void VoterState::keepalive_timer_cb() {
    auto timeout = BrokerConfig::get().leader_append_t();
    broker().send_broadcast(ElectionKeepAliveMessage(broker().uuid()));
    ka_timer_.expires_after(std::chrono::milliseconds(timeout));
    ka_timer_.async_wait([ptr = broker().get_state_handle(), seq = broker().seq(), &b = broker()](boost::system::error_code ec) {
        if (ec) return;
        if (b.seq() != seq) return;
        dynamic_cast<VoterState*>(ptr.get())->keepalive_timer_cb();
    });
}

void VoterState::reset_election_timer() {
    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<long> dist(
        BrokerConfig::get().election_timeout_min().count(), BrokerConfig::get().election_timeout_max().count());

    election_timer_.cancel();
    election_timer_.expires_after(std::chrono::milliseconds(dist(rng)));
    election_timer_.async_wait([ptr = broker().get_state_handle(), seq = broker().seq(), &b = broker()](boost::system::error_code ec) {
        if (ec) return;
        if (b.seq() != seq) return;
        dynamic_cast<VoterState*>(ptr.get())->on_election_timeout();
    });
}

void VoterState::on_election_timeout() {
    this->log(LogLevel::INFO, "Election timeout, becoming candidate (term=" + std::to_string(term_ + 1) + ")");
    auto& b = broker();
    b.send_broadcast(RequestVoteMessage{b.uuid(), term_ + 1, log().starting_index(), log().latest_log_index()});
    auto new_state = std::make_shared<CandidateState>(std::move(*this), term_ + 1);
    b.transition(std::move(new_state));
}

VoterState::~VoterState() {
}

} //namespace chat::broker