#include "broker/state/init_state.hpp"

#include <boost/asio/error.hpp>
#include <optional>
#include <random>
#include <string>

#include "broker/i_broker.hpp"
#include "broker/protocol/broker_message.hpp"
#include "broker/state/worker_state.hpp"
#include "common/utils/logger.hpp"
#include "broker/state/leader_state.hpp"
#include "broker/config/broker_config.hpp"

namespace chat::broker {

InitBrokerState::InitBrokerState(IBroker& broker)
: BrokerState(broker)
, discovery_timer_(broker.ctx())
, expire_timer_(broker.ctx())
{
    start_discovery_broadcast();
    reset_expiration_timer();
}

void InitBrokerState::on_map(const BrokerMapMessage& msg) {
    // case 1: leader responded with broker map and assigned UUID
    discovery_timer_.cancel();
    expire_timer_.cancel();

    // rebuild our broker map from the leader's snapshot
    broker_map().clear();
    for (const auto& desc : msg.map()) {
        broker_map().add(desc.uuid(), desc);
    }

    this->log(LogLevel::INFO, 
                    "Received BrokerMap: assigned uuid=" + std::to_string(msg.assigned()) +
                        ", leader=" + std::to_string(msg.leader()) +
                        ", map size=" + std::to_string(broker_map().size()));

    // acknowledge the map to the leader using sender() 
    broker().send_to_endpoint(msg.sender(), MapAckMessage{msg.assigned()});
    broker().set_uuid(msg.assigned());

    // Transition to WorkerState
    auto& b = broker();
    discovery_timer_.cancel();
    expire_timer_.cancel();
    auto new_state = std::make_unique<WorkerState>(std::move(*this), msg.leader(), msg.epoch());
    b.transition(std::move(new_state));
}

void InitBrokerState::on_discovery(const DiscoveryMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_mapack(const MapAckMessage& msg) {
    (void) msg;
    // we are not a leader -> ignore stray MapAck messages
}

void InitBrokerState::on_leave(const BrokerLeaveMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_endquiescence(const EndQuiescenceMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_requestvote(const RequestVoteMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_voteack(const VoteAckMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_logappend(const LogAppendMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_logack(const LogAckMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_logcommit(const LogCommitMessage& msg) {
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

void InitBrokerState::on_newmessage(const NewChatMessage& msg) {
    (void) msg;
    //We are not in a network yet!
}

void InitBrokerState::on_clientsendreq(const ClientSendRequestMessage& msg) {
    //FIXME
}

void InitBrokerState::become_leader() {
    // 
    auto& b = broker();
    this->log(LogLevel::INFO, "No brokers found, becoming quiescent leader (uuid=1, epoch=1)");
    auto new_state = std::make_unique<LeaderState>(std::move(*this), /*epoch=*/1, /*quiescent=*/true);
    b.transition(std::move(new_state));
}

void InitBrokerState::start_discovery_broadcast() {
    this->log(LogLevel::DEBUG, "Broadcasting DiscoveryMessage...");
    broker().send_broadcast(DiscoveryMessage{});

    discovery_timer_.expires_after(BrokerConfig::get().init_discovery_t());
    discovery_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        start_discovery_broadcast();
    });
}

void InitBrokerState::reset_expiration_timer() {
    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<long> dist(
        BrokerConfig::get().init_discovery_expire_min().count(), BrokerConfig::get().init_discovery_expire_max().count());

    expire_timer_.expires_after(std::chrono::milliseconds(dist(rng)));
    expire_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        on_discovery_expired();
    });
}

void InitBrokerState::on_discovery_expired() {
    this->log(LogLevel::DEBUG, "Expire timer fired. Becoming leader.");
    become_leader();
}

InitBrokerState::~InitBrokerState() {
    discovery_timer_.cancel();
    expire_timer_.cancel();
}

} //namespace chat::broker
