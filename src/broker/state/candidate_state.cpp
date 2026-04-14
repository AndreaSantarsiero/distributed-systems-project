#include "candidate_state.hpp"

#include "protocol/broker_message.hpp"
#include "state/leader_state.hpp"
#include "state/voter_state.hpp"
#include "state/worker_state.hpp"
#include "broker.hpp" 

#include <memory>
#include <stdexcept>

namespace chat::broker {

CandidateState::CandidateState(BrokerState&& state, uint64_t term)
: BrokerState(std::move(state)), term_(term) {}

CandidateState::~CandidateState(){}

void CandidateState::on_logappend(const LogAppendMessage& msg) {
    if(msg.current_epoch() <= term_) return;
    auto& queue = queue_;
    auto newstate = std::make_unique<WorkerState>(std::move(*this), msg.current_epoch());
    auto leader = msg.leader_uuid();
    auto leader_desc = broker_map().fetch(leader);
    if(!leader_desc.has_value()) {
        //FIXME reset broker to reconnect
        throw std::logic_error("Broker map was out of sync, resetting!");
    }
    this->broker().transition(std::move(newstate));
    for(auto& ref : queue) {
        broker().send_to(leader_desc.value(), ref);
    }
}

void CandidateState::on_logcommit(const LogCommitMessage& msg) {
    if(msg.epoch() <= term_) return;
    auto& queue = queue_;
    auto newstate = std::make_unique<WorkerState>(std::move(*this), msg.epoch());
    auto leader = msg.leader_uuid();
    auto leader_desc = broker_map().fetch(leader);
    if(!leader_desc.has_value()) {
        //FIXME reset broker to reconnect
        throw std::logic_error("Broker map was out of sync, resetting!");
    }
    this->broker().transition(std::move(newstate));
    for(auto& ref : queue) {
        broker().send_to(leader_desc.value(), ref);
    }
}

void CandidateState::on_retransmitreq(const RetransmitRequestMessage& msg) {
    if(msg.epoch() > chat().current_epoch()) return;
    if(msg.index() > chat().latest_index(msg.epoch())) return;
    auto dest = broker_map().fetch(msg.uuid());
    if(!dest.has_value()) return;
    auto to_send = chat().get_all_since(msg.epoch(), msg.index());
    auto retransmit = RetransmitMessage(broker().uuid(), std::move(to_send));
    broker().send_to(dest.value(), retransmit);
}

void CandidateState::on_newmessage(const NewChatMessage& msg) {
    queue_.emplace_back(msg);
}

void CandidateState::on_requestvote(const RequestVoteMessage& msg) {
    if(msg.term() <= term_) return;
    if(msg.log_epoch() < chat().current_epoch()) return;
    if(msg.log_index() < chat().latest_index(chat().current_epoch())) return;
    if(msg.uuid() <= broker().uuid()) return;
    this->log(LogLevel::INFO, "Yielding candidacy and voting for new candidate " + std::to_string(msg.uuid()) + " (term=" + std::to_string(msg.term()) + ")");
    auto new_state = std::make_unique<VoterState>(std::move(*this), msg.uuid(), msg.term(), msg.log_epoch(), msg.log_index());
    broker().transition(std::move(new_state));
}

void CandidateState::on_voteack(const VoteAckMessage& msg) {
    if(msg.term()!=term_) return;
    if(votes_.contains(msg.uuid())) return;
    votes_.insert(msg.uuid());
    this->log(LogLevel::DEBUG, "Received vote ack from " + std::to_string(msg.uuid()) + ", total block=" + std::to_string(votes_.size()));
    if(votes_.size() < majority(broker_map().size())) return;
    this->log(LogLevel::INFO, "Quorum achieved! Terminating election and transitioning to Leader (term=" + std::to_string(term_ + 1) + ")");
    auto new_state = std::make_unique<LeaderState>(std::move(*this), term_+1, false);
    broker().transition(std::move(new_state));
}

void CandidateState::on_retransmit(const RetransmitMessage& msg) {
    (void) msg;
    //If i received this, this means I wasn't up to par. ERROR
}

void CandidateState::on_logack(const LogAckMessage& msg) {
    (void) msg;
    //I'm a candidate, I'm getting acks either obsolete or misdirected.
}

void CandidateState::on_join(const BrokerJoinMessage& msg) {
    (void) msg;
    //Discovery/Leaving/Quiescence is turned off during elections.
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


} //namespace chat::broker