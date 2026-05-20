#include "broker/state/candidate_state.hpp"

#include "broker/config/broker_config.hpp"
#include "broker/state/broker_state.hpp"
#include "broker/state/leader_state.hpp"
#include "broker/state/voter_state.hpp"
#include "broker/state/worker_state.hpp"
#include "broker/i_broker.hpp" 
#include "common/protocol/broker_message.hpp"
#include "common/protocol/client_message.hpp"

#include <boost/system/error_code.hpp>
#include <chrono>
#include <cstdint>
#include <memory>
#include <random>
#include <string>

namespace chat::broker {

CandidateState::CandidateState(BrokerState&& state, uint64_t term)
: BrokerState(std::move(state))
, term_(term)
, times_(0)
, liveness_timer_(broker().ctx())
, election_timer_(broker().ctx()){
    votes_.insert(broker().uuid());
    for(auto& [uuid, ignore] : broker_map().entries()) {
        last_ka_[uuid] = std::chrono::steady_clock::now();
    }
}

CandidateState::CandidateState(BrokerState&& state, uint64_t term, uint64_t times_reset, std::unordered_map<uint64_t, std::chrono::steady_clock::time_point>&& last_ka)
: BrokerState(std::move(state))
, term_(term)
, times_(times_reset)
, last_ka_(last_ka)
, liveness_timer_(broker().ctx())
, election_timer_(broker().ctx()) {
    votes_.insert(broker().uuid());
}

void CandidateState::restart_timers() {
    BrokerState::restart_timers();
    reset_liveness_timer();
    reset_election_timer();
}

void CandidateState::stop_timers() {
    BrokerState::stop_timers();
    liveness_timer_.cancel();
    election_timer_.cancel();
}

void CandidateState::on_logappend(const LogAppendMessage& msg) {
    if(msg.current_epoch() <= term_) return;
    auto leader_desc = broker_map().fetch(msg.leader_uuid());
    if(!leader_desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    auto new_state = std::make_shared<WorkerState>(std::move(*this), msg.leader_uuid(), msg.current_epoch());
    this->broker().transition(std::move(new_state));
}

void CandidateState::on_logcommit(const LogCommitMessage& msg) {
    if(msg.epoch() <= term_) return;
    auto leader_desc = broker_map().fetch(msg.leader_uuid());
    if(!leader_desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    auto new_state = std::make_shared<WorkerState>(std::move(*this), msg.leader_uuid(), msg.epoch());
    this->broker().transition(std::move(new_state));
}

void CandidateState::on_retransmitreq(const RetransmitRequestMessage& msg) {
    if(msg.epoch() > log().current_epoch()) return;
    if(msg.index() > log().latest_log_index()) return;
    auto dest = broker_map().fetch(msg.uuid());
    if(!dest.has_value()) return;
    auto to_send = log().get_all_since(msg.index());
    auto retransmit = RetransmitMessage(broker().uuid(), std::move(to_send));
    broker().send_to(dest.value(), retransmit);
}

void CandidateState::on_requestvote(const RequestVoteMessage& msg) {
    if(msg.term() < term_) return;
    bool better = is_better(log().latest_log_index(), msg.log_index(), msg.starting_index());
    if(!better) {
        this->log(LogLevel::INFO, "uuid: "+std::to_string(msg.uuid())+"on higher term with indexes: ("+std::to_string(msg.starting_index())+","+std::to_string(msg.log_index())+"), matching and sending request_vote." + std::to_string(msg.uuid()) + " (term=" + std::to_string(msg.term()) + ")");
        term_ = msg.term();
        broker().send_broadcast(RequestVoteMessage(broker().uuid(), term_, log().starting_index(), log().latest_log_index()));
        return;
    }
    this->log(LogLevel::INFO, "Yielding candidacy and voting for new candidate " + std::to_string(msg.uuid()) + " with indexes: ("+std::to_string(msg.starting_index())+","+std::to_string(msg.log_index())+"), sending request_vote." + " (term=" + std::to_string(msg.term()) + ")");
    auto desc = broker_map().fetch(msg.uuid());
    if(!desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    auto& b = broker();
    auto e = log().latest_log_epoch();
    auto i = log().latest_log_index();
    
    b.send_to(desc.value(), VoteAckMessage(msg.uuid(), msg.term()));
    b.send_to(desc.value(), RetransmitRequestMessage(b.uuid(), e, i));
    auto new_state = std::make_shared<VoterState>(std::move(*this), msg.uuid(), msg.term(), msg.starting_index(), msg.log_index());
    broker().transition(std::move(new_state));
}

void CandidateState::on_voteack(const VoteAckMessage& msg) {
    if(msg.term()!=term_) return;
    if(votes_.contains(msg.uuid())) return;
    votes_.insert(msg.uuid());
    this->log(LogLevel::DEBUG, "Received vote ack from " + std::to_string(msg.uuid()) + ", total block=" + std::to_string(votes_.size()));
    auto alive = broker_map().size() - timed_out_.size();
    if(votes_.size() < majority(alive)) return;
    this->log(LogLevel::INFO, "Quorum achieved! Terminating election and transitioning to Leader (term=" + std::to_string(term_ + 1) + ")");
    auto& b = broker();
    auto new_state = std::make_shared<LeaderState>(std::move(*this), term_+1);
    b.transition(std::move(new_state));
}

void CandidateState::on_electionkeepalive(const ElectionKeepAliveMessage& msg) {
    if(!broker_map().fetch(msg.uuid()).has_value()) {
        log(LogLevel::WARN, "Received keepalive from invalid client uuid: "+std::to_string(msg.uuid())+", dropped");
        return;
    }
    last_ka_[msg.uuid()] = std::chrono::steady_clock::now();
    if(timed_out_.contains(msg.uuid())) {
        log(LogLevel::INFO, "Broker uuid: "+std::to_string(msg.uuid())+" came back!");
        timed_out_.erase(msg.uuid());
    }
}

void CandidateState::on_sendreq(const SendReqMessage& msg) {
    (void) msg;
    //Dropped, we cannot act on it.
}

void CandidateState::on_retransmit(const RetransmitMessage& msg) {
    (void) msg;
    //If i received this, this means I wasn't up to par. ERROR
}

void CandidateState::on_logack(const LogAckMessage& msg) {
    (void) msg;
    //I'm a candidate, I'm getting acks either obsolete or misdirected.
}

void CandidateState::on_leave(const BrokerLeaveMessage& msg) {
    (void) msg;
    //Discovery/Leaving/Quiescence is turned off during elections.
}

void CandidateState::on_discovery(const DiscoveryMessage& msg) {
    (void) msg;
    //Discovery/Leaving/Quiescence is turned off during elections.
}

void CandidateState::on_endquiescence(const EndQuiescenceMessage& msg) {
    (void) msg;
    //Discovery/Leaving/Quiescence is turned off during elections.
}

void CandidateState::on_map(const BrokerMapMessage& msg) {
    (void) msg;
    //Discovery/Leaving/Quiescence is turned off during elections.
}

void CandidateState::on_clientsendreq(const ClientSendRequestMessage& msg) {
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

bool CandidateState::is_better(uint64_t my_index, uint64_t their_index, uint64_t starting_index) {
    if(my_index < their_index) return true;
    if(my_index == their_index && log().starting_index() > starting_index) return true;
    return false;
}

void CandidateState::reset_liveness_timer() {
    auto timeout = BrokerConfig::get().worker_liveness_timeout();
    auto now = std::chrono::steady_clock::now();
    for(auto& [uuid, timestamp] : last_ka_) {
        if(broker().uuid() == uuid || timed_out_.contains(uuid)) continue;
        if(now - timestamp < timeout) continue;
        log(LogLevel::INFO, "Broker uuid: "+std::to_string(uuid)+" timed out during election, ignoring him for majority count");
        timed_out_.insert(uuid);
    }
    auto alive = broker_map().size() - timed_out_.size();
    if(votes_.size() >= majority(alive)) {
        this->log(LogLevel::INFO, "Quorum achieved! Terminating election and transitioning to Leader (term=" + std::to_string(term_ + 1) + ")");
        auto& b = broker();
        auto new_state = std::make_shared<LeaderState>(std::move(*this), term_+1);
        b.transition(std::move(new_state));
        return;
    }
    liveness_timer_.expires_after(timeout/4);
    liveness_timer_.async_wait([ptr = broker().get_state_handle(), seq = broker().seq(), &b = broker()](boost::system::error_code ec){
        if(ec) return;
        if (b.seq() != seq) return;
        dynamic_cast<CandidateState*>(ptr.get())->reset_liveness_timer();
    });
}

void CandidateState::reset_election_timer() {
    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<long> dist(
        BrokerConfig::get().election_timeout_min().count(), BrokerConfig::get().election_timeout_max().count());

    election_timer_.cancel();
    election_timer_.expires_after(std::chrono::milliseconds(dist(rng)));
    election_timer_.async_wait([ptr = broker().get_state_handle(), seq = broker().seq(), &b = broker()](boost::system::error_code ec) {
        if (ec) return;
        if (b.seq() != seq) return;
        dynamic_cast<CandidateState*>(ptr.get())->on_election_timeout();
    });
}

void CandidateState::on_election_timeout() {
    if(times_ == MAX_TIMES) {
        this->log(LogLevel::INFO, "Tried for the max amount of times to be elected, network is less than two and no agreement can be guaranteed, resetting.");
        broker().reset();
        return;
    }
    this->log(LogLevel::INFO, "Election timeout, trying again: (term=" + std::to_string(term_ + 1) + ", retry #"+std::to_string(times_+1)+")");
    broker().send_broadcast(RequestVoteMessage{broker().uuid(), term_ + 1, log().starting_index(), log().latest_log_index()});
    auto new_state = std::make_shared<CandidateState>(std::move(*this), term_ + 1, times_+1, std::move(last_ka_));
    broker().transition(std::move(new_state));
}

CandidateState::~CandidateState() {
}


} //namespace chat::broker