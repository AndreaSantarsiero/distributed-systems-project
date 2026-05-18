#include "broker/state/init_state.hpp"

#include <boost/asio/error.hpp>
#include <random>
#include <string>

#include "broker/i_broker.hpp"
#include "broker/state/worker_state.hpp"
#include "broker/state/leader_state.hpp"
#include "broker/config/broker_config.hpp"
#include "common/protocol/broker_message.hpp"
#include "common/protocol/client_message.hpp"
#include "common/utils/logger.hpp"

namespace chat::broker {

InitBrokerState::InitBrokerState(IBroker& broker)
: BrokerState(broker)
, discovery_timer_(broker.ctx())
, expire_timer_(broker.ctx())
{
    Logger::get_or().log(LogLevel::INFO, "Starting discovery...", "INIT");
}

void InitBrokerState::restart_timers() {
    BrokerState::restart_timers();
    start_discovery_broadcast();
    reset_expiration_timer();
}

void InitBrokerState::stop_timers() {
    BrokerState::stop_timers();
    discovery_timer_.cancel();
    expire_timer_.cancel();
}

void InitBrokerState::on_map(const BrokerMapMessage& msg) {
    
    broker_map().clear();
    for (const auto& desc : msg.map()) {
        broker_map().add(desc.uuid(), desc);
    }

    this->log(LogLevel::INFO, 
                    "Joining network with uuid=" + std::to_string(msg.assigned()) +
                        ", leader=" + std::to_string(msg.leader()) +
                        ", map size=" + std::to_string(broker_map().size()) + 
                        ", starting index: " + std::to_string(msg.starting()));

    // acknowledge the map to the leader using sender() 
    broker().set_uuid(msg.assigned());

    // Transition to WorkerState
    auto& b = broker();
    if(broker_map().size() >= BrokerConfig::get().min_brokers_for_operation()) {
        leave_quiescence();
    }
    auto new_state = std::make_shared<WorkerState>(std::move(*this), msg.leader(), msg.epoch(), msg.starting());
    b.transition(std::move(new_state));
}

void InitBrokerState::on_sendreq(const SendReqMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_discovery(const DiscoveryMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_leave(const BrokerLeaveMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_endquiescence(const EndQuiescenceMessage& msg) {
    (void) msg;
    reset_expiration_timer();
    //We are not in a network yet!
}

void InitBrokerState::on_requestvote(const RequestVoteMessage& msg) {
    (void) msg;
    reset_expiration_timer();
    //We are not in a network yet, but election ongoing, lets wait!.
}

void InitBrokerState::on_voteack(const VoteAckMessage& msg) {
    (void) msg;
    reset_expiration_timer();
    //We are not in a network yet, but election ongoing, lets wait!.
}

void InitBrokerState::on_electionkeepalive(const ElectionKeepAliveMessage& msg) {
    (void) msg;
    reset_expiration_timer();
    //We are not in a network yet, but election ongoing, lets wait!.
}

void InitBrokerState::on_logappend(const LogAppendMessage& msg) {
    (void) msg;
    reset_expiration_timer();
}

void InitBrokerState::on_logcommit(const LogCommitMessage& msg) {
    (void) msg;
    reset_expiration_timer();
}

void InitBrokerState::on_logack(const LogAckMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_retransmitreq(const RetransmitRequestMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_retransmit(const RetransmitMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_clientsendreq(const ClientSendRequestMessage& msg) {
    auto client_desc = client_map().fetch(msg.client_uuid());
    if(!client_desc.has_value()) {
        log(LogLevel::WARN, "Received request from invalid client uuid: "+std::to_string(msg.client_uuid())+", dropped");
        return;
    }
    log(LogLevel::WARN, "Refusing request from client uuid: "+std::to_string(msg.client_uuid())+", quiescence!");
    broker().send_to(client_desc.value(), client::SendRequestAckMessage(msg.req_id(), false));
}

void InitBrokerState::become_leader() {
    auto& b = broker();
    this->log(LogLevel::INFO, "No brokers found, becoming quiescent leader (uuid=0, epoch=1)");
    auto new_state = std::make_shared<LeaderState>(std::move(*this), /*epoch=*/1);
    b.transition(std::move(new_state));
}

void InitBrokerState::start_discovery_broadcast() {
    this->log(LogLevel::DEBUG, "Broadcasting DiscoveryMessage...");
    broker().send_broadcast(DiscoveryMessage{});

    discovery_timer_.expires_after(BrokerConfig::get().init_discovery_t());
    discovery_timer_.async_wait([ptr = broker().get_state_handle()](boost::system::error_code ec) {
        if (ec) return;
        dynamic_cast<InitBrokerState*>(ptr.get())->start_discovery_broadcast();
    });
}

void InitBrokerState::reset_expiration_timer() {
    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<long> dist(
        BrokerConfig::get().init_discovery_expire_min().count(), BrokerConfig::get().init_discovery_expire_max().count());
    
    expire_timer_.cancel();
    expire_timer_.expires_after(std::chrono::milliseconds(dist(rng)));
    expire_timer_.async_wait([ptr = broker().get_state_handle()](boost::system::error_code ec) {
        if (ec) return;
        dynamic_cast<InitBrokerState*>(ptr.get())->on_discovery_expired();
    });
}

void InitBrokerState::on_discovery_expired() {
    this->log(LogLevel::DEBUG, "Expire timer fired. Becoming leader.");
    become_leader();
}

InitBrokerState::~InitBrokerState() {
}

} //namespace chat::broker
