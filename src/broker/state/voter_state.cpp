#include "voter_state.hpp"
#include "protocol/broker_message.hpp"
#include "state/broker_state.hpp"
#include "state/worker_state.hpp"

#include "broker.hpp"

namespace chat::broker {

VoterState::VoterState(BrokerState&& base, uint64_t voted, uint64_t term, uint64_t voted_epoch, uint64_t voted_index) 
: BrokerState(std::move(base)), voted_(voted), term_(term), voted_epoch_(voted_epoch), voted_index_(voted_index) {
    BrokerState::chat().new_epoch(term);
}

VoterState::~VoterState() {}

void VoterState::on_logappend(const LogAppendMessage& msg) {
    auto newstate = std::make_unique<WorkerState>(std::move(*this), msg.current_epoch());
    //FIXME handle not knowing leader, and request handling for clients.
    auto leader = broker_map().fetch(voted_).value();
    this->broker().transition(std::move(newstate));
    for(auto& ref : queue_) {
        broker().send_to(leader, ref);
    }
}

void VoterState::on_logcommit(const LogCommitMessage& msg) {
    auto newstate = std::make_unique<WorkerState>(std::move(*this), msg.epoch());
    //FIXME handle not knowing leader and request handling for clients.
    auto leader = broker_map().fetch(voted_).value();
    this->broker().transition(std::move(newstate));
    for(auto& ref : queue_) {
        broker().send_to(leader, ref);
    }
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

} //namespace chat::broker