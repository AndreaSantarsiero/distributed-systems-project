#include "broker/state/leader_state.hpp"

#include <boost/asio/error.hpp>
#include <boost/asio/ip/address_v4.hpp>
#include <boost/date_time/posix_time/posix_time_duration.hpp>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "broker/broker.hpp"
#include "broker/log/log_state.hpp"
#include "broker/network/network_map.hpp"
#include "broker/config/broker_config.hpp"
#include "broker/state/broker_state.hpp"
#include "broker/state/voter_state.hpp"
#include "broker/state/worker_state.hpp"
#include "common/protocol/broker_message.hpp"
#include "common/protocol/client_message.hpp"
#include "common/utils/logger.hpp"

namespace chat::broker {

LeaderState::LeaderState(BrokerState&& base, uint64_t epoch)
: BrokerState(std::move(base)),
append_timer_(broker().ctx()),
liveness_timer_(broker().ctx())
{
    // Ensure leader is in its own broker map
    if(broker().uuid() == UINT64_MAX) {
        broker().set_uuid(generate_uuid());
    }
    auto ep = broker().endpoint();
    broker_map().add(broker().uuid(), NetDescriptor(broker().uuid(), ep.address().to_string(), ep.port()));
    for(auto& [uuid, descriptor] : broker_map().entries()) {
        last_ack_time_[uuid] = std::chrono::steady_clock::now();
        last_acked_[uuid] = 0;
    }

    for(auto& ref : log().get_all_since(log().latest_committed())) {
        if(!broker_map().fetch(ref.sender()).has_value()) continue;
        last_acked_[ref.sender()] = ref.req_id();
    }

    log().new_epoch(epoch);
    this->log(LogLevel::DEBUG, "LeaderState initialized (epoch=" + std::to_string(log().current_epoch()) + ", quiescent=" + std::to_string(is_quiescent()) + ")");

    for(auto& ref : get_pending_requests()) {
        auto index = log().next_index();
        auto entry = Entry(log().current_epoch(), index, broker().uuid(), ref.req_id(), ref.req_id());    
        log().append_message(entry);
        map_index_to_req(index, ref.req_id());
        apply_entry(entry);
    }

}

void LeaderState::restart_timers() {
    BrokerState::restart_timers();
    liveness_cb();
    log_append_cb();
}

void LeaderState::stop_timers() {
    BrokerState::stop_timers();
    liveness_timer_.cancel();
    append_timer_.cancel();
}

void LeaderState::on_discovery(const DiscoveryMessage& msg) {

    for(auto& [uuid, bd] : broker_map().entries()) {
        if(bd.address() == msg.sender().address().to_string() && bd.port() == msg.sender().port()) {
            log(LogLevel::DEBUG, "Dropping stale discovery");
            return;
        }
    }

    uint64_t new_uuid = generate_uuid();
    auto sender = msg.sender();
    auto new_bd = NetDescriptor(new_uuid, sender.address().to_string(), sender.port());
    broker_map().add(new_uuid, new_bd);

    std::vector<NetDescriptor> descriptors;
    for(const auto& pair : broker_map().entries()) {
        descriptors.push_back(pair.second);
    }
    
    last_ack_time_[new_uuid] = std::chrono::steady_clock::now();
    log().new_epoch(log().current_epoch()+1);
    broker().send_to_endpoint(sender, BrokerMapMessage{new_uuid, broker().uuid(), log().current_epoch(), log().next_index(), std::move(descriptors)});
    this->log(LogLevel::INFO, "New broker joined map: uuid=" + std::to_string(new_uuid) + " from " + sender.address().to_string()+":"+std::to_string(msg.sender().port()));

    append_entry(Entry(log().current_epoch(), log().next_index(), broker().uuid(), UINT64_MAX, new_bd));
    check_quorum();
}

void LeaderState::on_leave(const BrokerLeaveMessage& msg) {
    std::string str = "Graceful leave from broker " + std::to_string(msg.uuid());
    remove_broker(msg.uuid(), str);
}

void LeaderState::on_logappend(const LogAppendMessage& msg) {
    if(check_double_network(msg)) {
        broker().reset();
        return;
    }
    if (msg.current_epoch() > log().current_epoch()) {
        this->log(LogLevel::INFO, "Yielding leadership to another operating leader uuid: "+ std::to_string(msg.leader_uuid()));
        yield_leadership(msg.leader_uuid(), msg.current_epoch());
    } else {
        this->log(LogLevel::DEBUG, "Ignored stagnant LogAppendMessage");
    }
}

void LeaderState::on_logack(const LogAckMessage& msg) {
    // Update liveness tracking
    if(!broker_map().fetch(msg.uuid()).has_value()) {
        log(LogLevel::DEBUG, "Got ack from non existant broker uuid: "+std::to_string(msg.uuid()));
        return;
    }
    last_ack_time_[msg.uuid()] = std::chrono::steady_clock::now();

    if (is_quiescent()) {
        log(LogLevel::DEBUG, "Received quiescent keep alive ack");
        return;
    }

    auto& last_acked = last_acked_[msg.uuid()];
    if (last_acked < msg.last_acked()) {
        last_acked = msg.last_acked();
    }

    //Is it an ack we need?
    if(msg.index() == UINT64_MAX) {
        return;
    }

    if(msg.index() <= log().latest_committed()) {
        log(LogLevel::DEBUG, "Recieved ack for already committed entry ("+std::to_string(msg.epoch())+"."+std::to_string(msg.index())+") from uuid: "+std::to_string(msg.uuid()));
        return;
    }

    if(msg.index() >= log().next_index()) {
        log(LogLevel::INFO, "Recieved ack for non-existant committed entry ("+std::to_string(msg.epoch())+"."+std::to_string(msg.index())+") from uuid: "+std::to_string(msg.uuid()));
        return;
    }

    auto index_acks = acks_.find(msg.index());
    if(index_acks->second.contains(msg.uuid())) {
        log(LogLevel::INFO, "Recieved duplicate ack for entry ("+std::to_string(msg.epoch())+"."+std::to_string(msg.index())+") from uuid: "+std::to_string(msg.uuid()));
        return;
    }
    index_acks->second.insert(msg.uuid());

    auto maj = majority(broker_map().size());
    for(std::size_t i = log().latest_committed() + 1; i <= log().latest_log_index(); i++) {
        if(acks_[i].size() < maj) break;
        log().commit_message(i);
        log(LogLevel::INFO, "Committing index: "+std::to_string(i));
        broker().send_broadcast(LogCommitMessage(broker().uuid(), log().current_epoch(), i));
        commit_request_id(i);
        acks_.erase(i);
    }

}

void LeaderState::on_logcommit(const LogCommitMessage& msg) {
    if(msg.leader_uuid() == broker().uuid()) return;
    if(msg.epoch() > log().current_epoch()) {
        this->log(LogLevel::INFO, "Yielding leadership to another operating leader uuid: "+ std::to_string(msg.leader_uuid()));
        yield_leadership(msg.leader_uuid(), msg.epoch());
    }
}

void LeaderState::on_sendreq(const SendReqMessage& msg) {
    if(is_quiescent()) {
        log(LogLevel::INFO, "Received message during quiescence from uuid: " + std::to_string(msg.uuid()) + ", dropped");
        return;
    }
    //check if in order
    auto& last_acked = last_acked_[msg.uuid()];
    if (last_acked < msg.last_acked()) {
        last_acked = msg.last_acked();
    }

    if(msg.req_id() < last_acked) {
        log(LogLevel::DEBUG, "Received obsolete send request from broker uuid: "+std::to_string(msg.uuid())+", dropped!");
        return;
    } else if(msg.req_id() != last_acked + 1) {
        log(LogLevel::INFO, "Received out of order send request from broker uuid: "+std::to_string(msg.uuid())+" (last acked: "+std::to_string(last_acked)+", req_id: "+std::to_string(msg.req_id())+"), dropped!");
        return;
    } else {
        log(LogLevel::INFO, "Received send request from broker uuid: "+std::to_string(msg.uuid())+" (last acked: "+std::to_string(last_acked)+", req_id: "+std::to_string(msg.req_id())+"), accepted!");
    }
    
    auto index = log().next_index();
    auto entry = Entry(log().current_epoch(), index, msg.uuid(), msg.req_id(), msg.msg());
    append_entry(entry);
    apply_entry(entry);
    last_acked++;
}

void LeaderState::on_retransmitreq(const RetransmitRequestMessage& msg) {
    auto dest = broker_map().fetch(msg.uuid());
    if (dest) {
        auto entries = log().get_all_since(msg.index());
        if(entries.empty()) return;
        broker().send_to(*dest, RetransmitMessage{broker().uuid(), std::move(entries)});
    }
}

void LeaderState::on_requestvote(const RequestVoteMessage& msg) {
    if(msg.term() <= log().current_epoch()) {
        this->log(LogLevel::INFO, "Dropping obsolete RequestVoteMessage from uuid: "+ std::to_string(msg.uuid()));
        return;
    }
    if(msg.log_index() <= log().latest_log_index()) {
        this->log(LogLevel::INFO, "Dropping impossible RequestVoteMessage from uuid: "+ std::to_string(msg.uuid()));
        return;
    }
    this->log(LogLevel::INFO, "Fastforwarding to ack request from candidate " + std::to_string(msg.uuid()) + " in term " + std::to_string(msg.term()));
    auto& b = broker();
    auto desc = broker_map().fetch(msg.uuid());
    if(!desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    b.send_to(desc.value(), VoteAckMessage(b.uuid(), msg.term()));
    auto new_state = std::make_shared<VoterState>(
        std::move(*this), msg.uuid(), msg.term(), msg.starting_index(), msg.log_index()
    );
    b.transition(std::move(new_state));
}

void LeaderState::on_retransmit(const RetransmitMessage& msg) {
    (void) msg;
    //Only way we receive this is if it's stagnant.
}

void LeaderState::on_voteack(const VoteAckMessage& msg) {
    (void) msg;
    //Only way we receive this is if it's stagnant.
}

void LeaderState::on_electionkeepalive(const ElectionKeepAliveMessage& msg) {
    (void) msg;
    //We are not in a network yet, but election ongoing, lets wait!.
}

void LeaderState::on_map(const BrokerMapMessage& msg) {
    (void) msg;
    //No maps are accepted from other leaders, 
    //If this happens it means that eventually we'll get a logappend that will invalidate either him or us.
}

void LeaderState::on_endquiescence(const EndQuiescenceMessage& msg) {
    (void) msg;
    //Only way we receive this is if it's stagnant.
}

void LeaderState::on_clientsendreq(const ClientSendRequestMessage& msg) {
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

    auto req_id = store_client_request(msg);
    if(req_id == UINT64_MAX) {
        return;
    }
    auto index = log().next_index();
    auto entry = Entry(log().current_epoch(), index, broker().uuid(), req_id, ChatMessage(msg.msg(), broker().uuid(), msg.client_uuid()));    
    append_entry(entry);
    map_index_to_req(index, req_id);
    apply_entry(entry);
}

uint64_t LeaderState::generate_uuid() {
    return broker_map().next_uuid();
}

void LeaderState::append_entry(Entry entry) {
    if(entry.epoch() != log().current_epoch() || entry.index() != log().next_index()) {
        log(LogLevel::ERROR, "Failure to add entry to log!");
        return;
    }
    acks_[entry.index()] = std::unordered_set<uint64_t>();
    acks_[entry.index()].insert(broker().uuid());
    log().append_message(entry);
}

bool LeaderState::check_double_network(const LogAppendMessage& msg) {
    auto broker_it = broker_map().fetch(msg.leader_uuid());
    if(!broker_it.has_value()) {
        log(LogLevel::ERROR, "Detected network partition, received log append message from inexistant uuid: "+std::to_string(msg.leader_uuid()));
        return true;
    }
    auto bd = broker_it.value();
    if(bd.address() != msg.sender().address().to_string() && bd.port() != msg.sender().port()) {
        log(LogLevel::ERROR, "Detected network partition, received log append from known uuid with mismatching network endpoint: ("+msg.sender().address().to_string()+":"+std::to_string(msg.sender().port())+")");
        return true;
    }
    return false;
}

void LeaderState::yield_leadership(uint64_t uuid, uint64_t epoch) {
    auto& b = broker();
    auto desc = broker_map().fetch(uuid);
    if(!desc.has_value()) {
        log(LogLevel::ERROR, "Broker map out of sync, resetting!");
        broker().reset();
        return;
    }
    auto log_epoch = log().latest_log_epoch();
    auto log_index = log().latest_log_index();
    b.send_to(desc.value(), RetransmitRequestMessage(b.uuid(), log_epoch, log_index));
    auto next_state = std::make_shared<WorkerState>(std::move(*this), uuid, epoch);
    b.transition(std::move(next_state));
}

void LeaderState::check_quorum() {
    auto quiescent = is_quiescent();
    if (quiescent && broker_map().size() >= BrokerConfig::get().min_brokers_for_operation()) {
        this->log(LogLevel::INFO, "Quorum achieved. Exiting quiescence and increasing epoch to " + std::to_string(log().current_epoch() + 1));
        leave_quiescence();
        broker().send_broadcast(EndQuiescenceMessage{log().current_epoch()});
        log().new_epoch(log().current_epoch()+1);
    } else if(!quiescent && broker_map().size() < BrokerConfig::get().min_brokers_for_operation()) {
        this->log(LogLevel::INFO, "Quorum not obtainable. Entering quiescence.");
        enter_quiescence();
    }
}


void LeaderState::remove_broker(uint64_t uuid, const std::string& reason) {
    if(!broker_map().fetch(uuid).has_value()) return;
    broker_map().remove(uuid);
    last_ack_time_.erase(uuid);
    log().new_epoch(log().current_epoch()+1);
    append_entry(Entry(log().current_epoch(), log().next_index(), broker().uuid(), UINT64_MAX, uuid));
    this->log(LogLevel::INFO, "Broker uuid=" + std::to_string(uuid) + " removed from map (" + reason + ")");
    check_quorum();
}

void LeaderState::log_append_cb() {
    auto copy = log().get_all_since(log().latest_committed()+1);
    auto msg = LogAppendMessage(broker().uuid(), log().current_epoch(), log().latest_committed(), std::move(copy));
    broker().send_broadcast(msg);
    
    auto append_period = BrokerConfig::get().leader_append_t();
    append_timer_.expires_after(append_period);
    append_timer_.async_wait([ptr = broker().get_state_handle(), seq = broker().seq(), &b = broker()](boost::system::error_code ec) {
        if (ec) return;
        if (b.seq() != seq) return;
        dynamic_cast<LeaderState*>(ptr.get())->log_append_cb();
    }); 
}

void LeaderState::liveness_cb() {
    auto now = std::chrono::steady_clock::now();
    auto timeout = BrokerConfig::get().worker_liveness_timeout();

    // Check workers
    std::vector<uint64_t> dead_workers;
    for (const auto& [uuid, last_ack] : last_ack_time_) {
        if (uuid == broker().uuid()) continue; // skip self
        if (now - last_ack > timeout) {
            dead_workers.push_back(uuid);
        }
    }
    for (uint64_t uuid : dead_workers) {
        this->log(LogLevel::WARN, "Worker uuid=" + std::to_string(uuid) + " timed out (no ack for " 
            + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(timeout).count()) + "ms), removing from map");
        remove_broker(uuid, "liveness timeout");
    }

    liveness_timer_.expires_after(timeout);
    liveness_timer_.async_wait([ptr = broker().get_state_handle(), seq = broker().seq(), &b = broker()](boost::system::error_code ec) {
        if (ec) return;
        if (b.seq() != seq) return;
        dynamic_cast<LeaderState*>(ptr.get())->liveness_cb();
    });
}

LeaderState::~LeaderState() {
}

} //namespace chat::broker
