#include "broker/state/worker_state.hpp"

#include <boost/asio/error.hpp>
#include <cstdint>
#include <memory>
#include <random>
#include <string>

#include "broker/i_broker.hpp"
#include "common/protocol/broker_message.hpp"
#include "common/protocol/client_message.hpp"
#include "common/utils/logger.hpp"
#include "broker/state/candidate_state.hpp"
#include "broker/state/voter_state.hpp"
#include "broker/config/broker_config.hpp"

namespace chat::broker {

WorkerState::WorkerState(BrokerState&& base, uint64_t leader, uint64_t epoch)
: BrokerState(std::move(base)),
leader_uuid_(leader),
leader_timeout_timer_(broker().ctx())
{
    log().new_epoch(epoch);
}

WorkerState::WorkerState(BrokerState&& base, uint64_t leader, uint64_t epoch, uint64_t first_index)
: BrokerState(std::move(base)),
leader_uuid_(leader),
leader_timeout_timer_(broker().ctx())
{
    log().first_index(first_index);
    log().new_epoch(epoch);
}

void WorkerState::restart_timers() {
    BrokerState::restart_timers();
    reset_leader_timeout();
}

void WorkerState::stop_timers() {
    BrokerState::stop_timers();
    leader_timeout_timer_.cancel();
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

void WorkerState::on_endquiescence(const EndQuiescenceMessage& msg) {
    leave_quiescence();
    if (msg.epoch() > log().current_epoch()) {
        log().new_epoch(msg.epoch());
    }
}

void WorkerState::on_logappend(const LogAppendMessage& msg) {
    if(msg.current_epoch() < log().current_epoch()) return;
    reset_leader_timeout();
    if(msg.current_epoch() > log().current_epoch()) {
        log(LogLevel::INFO, "Fastforwarding to epoch: "+std::to_string(msg.current_epoch())+", leader: "+std::to_string(msg.leader_uuid()));
        leader_uuid_ = msg.leader_uuid();
        log().new_epoch(msg.current_epoch());
    }

    auto leader_desc = broker_map().fetch(leader_uuid_);
    if(!leader_desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    //Heartbeat ack
    auto on_par = msg.latest_committed() <= log().latest_committed();
    auto missing = log().latest_log_index() < msg.latest_committed();
    if (on_par && msg.to_append().empty()) {
        log(LogLevel::DEBUG, "Sending heartbeat ack!");
        broker().send_to(leader_desc.value(), LogAckMessage{broker().uuid(), last_acked_req(), UINT64_MAX, UINT64_MAX});
        return;
    }

    if(missing) {
        log(LogLevel::INFO, "Network has committed missing log entries, requesting retransmit");
        broker().send_to(leader_desc.value(), RetransmitRequestMessage(broker().uuid(), log().latest_log_epoch(), log().latest_log_index()));
    } else if (!on_par) {
        log(LogLevel::INFO, "Missed commits on present entries, jumping ahead");
        for(uint64_t i = log().latest_committed() + 1; i <= msg.latest_committed(); i++) {
            log().commit_message(msg.latest_committed());
        }
    }

    for(auto& ref : msg.to_append()) {
        broker().send_to(leader_desc.value(), LogAckMessage(broker().uuid(), last_acked_req(),  ref.epoch(), ref.index()));
        if(ref.index() <= log().latest_log_index()) continue;
        if(log().append_message(ref) == LogStatus::OK) {
            apply_entry(ref);
            log(LogLevel::INFO, "Appended and applied message ("+std::to_string(ref.epoch())+","+std::to_string(ref.index())+") to log");
        } else {
            break;
        }
        if(ref.sender() == broker().uuid() && ref.req_id() != UINT64_MAX) {
            map_index_to_req(ref.index(), ref.req_id());
        }
    }
    
    if(!is_quiescent() && broker_map().size() < BrokerConfig::get().min_brokers_for_operation()) {
        enter_quiescence();
    }

    auto requests = get_pending_requests();
    for(auto& ref : requests) {
        broker().send_to(leader_desc.value(), ref);
    }
}

void WorkerState::on_logcommit(const LogCommitMessage& msg) {
    if(msg.epoch() > log().current_epoch()) {
        log(LogLevel::INFO, "Received log commit from higher epoch, fastforwarding");
        log().new_epoch(msg.epoch());
    } else if(msg.leader_uuid() != leader_uuid_) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    } 

    bool missing = false;

    for(std::size_t i = log().latest_committed() + 1; i <= msg.index(); i++) {
        auto status = log().commit_message(i);
        commit_request_id(i);
        if(status == LogStatus::OUT_OF_SEQUENCE) {
            missing = true;
            break;
        }
    }

    if(missing) {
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
    for (auto& entry : msg.retransmitted()) {
        if(entry.index() <= log().latest_log_index()) continue;
        log().append_message(entry);
        if(entry.sender() == broker().uuid()) {
            map_index_to_req(entry.index(), entry.req_id());
        }
        commit_request_id(entry.index());
        apply_entry(entry);
        auto dest = broker_map().fetch(leader_uuid_);
        if(!dest.has_value()) {
            log(LogLevel::ERROR, "Broker map out of sync, resetting!");
            broker().reset();
            return;
        }
        broker().send_to(dest.value(), LogAckMessage{broker().uuid(), last_acked_req(), entry.epoch(), entry.index()});
    }
}

void WorkerState::on_requestvote(const RequestVoteMessage& msg) {
    if (msg.term() <= log().current_epoch()) return;

    bool vote = msg.log_index() > log().latest_log_index() || (msg.log_index() == log().latest_log_index() && msg.starting_index() < log().starting_index());

    if (vote) {
        this->log(LogLevel::INFO, "Voting for candidate " + std::to_string(msg.uuid()) + " in term " + std::to_string(msg.term()));
        auto desc = broker_map().fetch(msg.uuid());
        if(!desc.has_value()) {
            log(LogLevel::ERROR, "Broker map out of sync, resetting!");
            broker().reset();
            return;
        }
        broker().send_to(desc.value(), VoteAckMessage(broker().uuid(), msg.term()));
        if(msg.log_index() > log().latest_log_index()) {
            broker().send_to(desc.value(), RetransmitRequestMessage(broker().uuid(), msg.term(), log().latest_log_index()));
        }
        auto new_state = std::make_shared<VoterState>(
            std::move(*this), msg.uuid(), msg.term(), msg.starting_index(), msg.log_index()
        );
        broker().transition(std::move(new_state));
    } else {
        this->log(LogLevel::INFO, "Received a vote request from an inferior candidate, becoming candidate for term: " + std::to_string(msg.term()+1));
        broker().send_broadcast(RequestVoteMessage(broker().uuid(), msg.term()+1, log().starting_index(), log().latest_log_index()));
        auto new_state = std::make_shared<CandidateState>(std::move(*this), msg.term()+1);
        broker().transition(std::move(new_state));
    }
}

void WorkerState::on_sendreq(const SendReqMessage& msg) {
    (void) msg;
    //Dropped
}

void WorkerState::on_voteack(const VoteAckMessage& msg) {
    (void) msg;
    // Ignored, worker is not a candidate
}

void WorkerState::on_electionkeepalive(const ElectionKeepAliveMessage& msg) {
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

void WorkerState::on_clientsendreq(const ClientSendRequestMessage& msg) {
    auto client_it = client_map().fetch(msg.client_uuid());
    if(!client_it.has_value()) {
        log(LogLevel::WARN, "Received send request from invalid client uuid: "+std::to_string(msg.client_uuid())+", dropped");
        return;
    }
    reset_liveness_timestamp(msg.client_uuid());

    if(is_quiescent()) {   
        log(LogLevel::WARN, "QUIESCENCE: Refusing request from client uuid: "+std::to_string(msg.client_uuid())+", dropped");
        broker().send_to(client_it.value(), client::SendRequestAckMessage(msg.req_id(), false));
        return;
    }

    auto id = store_client_request(msg);
    if(id == UINT64_MAX) {
        return;
    }

    auto desc = broker_map().fetch(leader_uuid_);
    if(!desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }   
    auto requests = get_pending_requests(); 
    broker().send_to(desc.value(), requests.front());
}

void WorkerState::reset_leader_timeout() {
    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<long> dist(
        BrokerConfig::get().election_timeout_min().count(), BrokerConfig::get().election_timeout_max().count());
    
    leader_timeout_timer_.cancel();
    leader_timeout_timer_.expires_after(std::chrono::milliseconds(dist(rng)));
    leader_timeout_timer_.async_wait([ptr = broker().get_state_handle(), seq = broker().seq(), &b = broker()](boost::system::error_code ec) {
        if (ec) return;
        if (b.seq() != seq) return;
        dynamic_cast<WorkerState*>(ptr.get())->on_leader_timeout();
    });
}

void WorkerState::on_leader_timeout() {
    this->log(LogLevel::INFO, "Initiating election for term " + std::to_string(log().current_epoch() + 1));
    auto& b = broker();
    auto epoch = log().current_epoch();
    b.send_broadcast(RequestVoteMessage{b.uuid(), epoch + 1, log().starting_index(), log().latest_log_index()});
    auto new_state = std::make_shared<CandidateState>(std::move(*this), epoch + 1);
    b.transition(std::move(new_state));
}

WorkerState::~WorkerState() {
}

}
