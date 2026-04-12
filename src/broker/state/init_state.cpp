#include "init_state.hpp"

#include <boost/asio/error.hpp>
#include <iostream>
#include <random>

#include "broker.hpp"
#include "utils/logger.hpp"
#include "state/leader_state.hpp"
#include "state/worker_state.hpp"
#include "config/broker_config.hpp"

namespace chat::broker {

InitBrokerState::InitBrokerState(Broker& broker)
: BrokerState(broker)
, discovery_timer_(broker.context())
, expire_timer_(broker.context())
{
    start_discovery_broadcast();
    reset_expire_timer();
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

void InitBrokerState::reset_expire_timer() {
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
    this->log(LogLevel::DEBUG, "Expire timer fired. Assessing handshake state.");
    discovery_timer_.cancel();

    if (!map_received_) {
        // no leader ever responded -> case 2
        handle_first_node();
    } else {
        // leader crashed during handshake -> restart discovery from scratch
        this->log(LogLevel::WARN, "Leader appears crashed during join handshake, restarting discovery");
        map_received_ = false;
        quiescent_wait_ = false;
        assigned_uuid_ = 0;
        leader_uuid_ = 0;
        start_discovery_broadcast();
        reset_expire_timer();
    }
}

void InitBrokerState::handle_first_node() {
    // case 2: no broker present, become leader of epoch 0 (quiescent)
    auto& b = broker();
    b.set_uuid(1);
    this->log(LogLevel::INFO, "No brokers found, becoming quiescent leader (uuid=1, epoch=0)");
    auto new_state = std::make_unique<LeaderState>(std::move(*this), /*epoch=*/0, /*quiescent=*/true);
    b.transition(std::move(new_state));
}

void InitBrokerState::on_discovery(const DiscoveryMessage& msg) {
    (void) msg;
    this->log(LogLevel::DEBUG, "Ignored DiscoveryMessage from starting broker (we are evaluating leader as well)");
    // we are not a leader, ignore discovery messages from other initializing brokers
}

void InitBrokerState::on_map(const BrokerMapMessage& msg) {
    if (map_received_) return;
    // case 1: leader responded with broker map and assigned UUID
    discovery_timer_.cancel();
    expire_timer_.cancel();

    assigned_uuid_ = msg.assigned();
    leader_uuid_ = msg.leader();
    broker().set_uuid(assigned_uuid_);

    // rebuild our broker map from the leader's snapshot
    broker_map().clear();
    for (const auto& desc : msg.map()) {
        broker_map().add(desc.uuid(), desc);
    }

    this->log(LogLevel::INFO, 
                    "Received BrokerMap: assigned uuid=" + std::to_string(assigned_uuid_) +
                        ", leader=" + std::to_string(leader_uuid_) +
                        ", map size=" + std::to_string(broker_map().size()));

    // acknowledge the map to the leader using last_sender() since the leader's own descriptor may lack its address
    broker().send_to_endpoint(broker().last_sender(), MapAckMessage{assigned_uuid_});

    map_received_ = true;
    // start expire timer. If no BrokerJoinMessage arrives, leader may have crashed
    reset_expire_timer();
}

void InitBrokerState::on_mapack(const MapAckMessage& msg) {
    (void) msg;
    // we are not a leader -> ignore stray MapAck messages
}

void InitBrokerState::on_join(const BrokerJoinMessage& msg) {
    if (!map_received_) return;

    // update our map with the new broker that just joined, even if it's not us
    broker_map().add(msg.uuid(), BrokerDescriptor(msg.uuid(), msg.addr(), msg.port()));

    if (msg.uuid() != assigned_uuid_) {
        // since this message is not for us, we just update our map and wait for the leader to confirm our join
        return;
    }

    // our join was confirmed by the leader
    expire_timer_.cancel();
    discovery_timer_.cancel();

    Logger::get_or().log(LogLevel::INFO, 
                    "Join confirmed by leader, assigned uuid=" + std::to_string(assigned_uuid_) +
                        ", map size=" + std::to_string(broker_map().size()));

    if (broker_map().size() >= BrokerConfig::get().min_brokers_for_operation()) {
        // case 1: enough brokers for fault tolerance -> become worker
        auto& b = broker();
        auto new_state = std::make_unique<WorkerState>(std::move(*this), /*epoch=*/0);
        b.transition(std::move(new_state));
    } else {
        // case 3: not enough brokers yet -> wait for EndQuiescenceMessage
        this->log(LogLevel::INFO, 
            "Not enough brokers for operation yet (need " + std::to_string(BrokerConfig::get().min_brokers_for_operation()) +
            ", have " + std::to_string(broker_map().size()) + "), waiting for more to join");
        quiescent_wait_ = true;
    }
}

void InitBrokerState::on_leave(const BrokerLeaveMessage& msg) {
    if (!map_received_) return;
    // keep our map up-to-date while waiting
    broker_map().remove(msg.uuid());
}

void InitBrokerState::on_endquiescence(const EndQuiescenceMessage& msg) {
    // case 3 resolution: leader signals enough brokers have joined
    expire_timer_.cancel();
    discovery_timer_.cancel();

    this->log(LogLevel::INFO, "Received EndQuiescence: starting as worker (epoch=" + std::to_string(msg.epoch()) + ")");

    auto& b = broker();
    auto new_state = std::make_unique<WorkerState>(std::move(*this), msg.epoch());
    b.transition(std::move(new_state));
}

void InitBrokerState::on_requestvote(const RequestVoteMessage& msg) {
    (void) msg;
    this->log(LogLevel::DEBUG, "Ignored RequestVoteMessage (canceling expire timer to prevent false quorum)");
    // an election is in progress, but we cannot vote (no uuid, no log)
    // cancel expire timer in order to prevent false case 2
    expire_timer_.cancel();
}

void InitBrokerState::on_voteack(const VoteAckMessage& msg) {
    (void) msg;
}

void InitBrokerState::on_logappend(const LogAppendMessage& msg) {
    (void) msg;
    this->log(LogLevel::DEBUG, "Ignored LogAppendMessage (canceling expire timer since leader is alive)");
    // leader is alive and broadcasting -> our discovery will be answered
    // cancel expire timer in order to prevent false case 2
    expire_timer_.cancel();
}

void InitBrokerState::on_logack(const LogAckMessage& msg) {
    (void) msg;
}

void InitBrokerState::on_logcommit(const LogCommitMessage& msg) {
    (void) msg;
}

void InitBrokerState::on_retransmitreq(const RetransmitRequestMessage& msg) {
    (void) msg;
}

void InitBrokerState::on_retransmit(const RetransmitMessage& msg) {
    (void) msg;
}

void InitBrokerState::on_newmessage(const NewChatMessage& msg) {
    (void) msg;
    this->log(LogLevel::DEBUG, "Dropped NewChatMessage (node is not operational yet)");
    // client sent us a message but we're not operational yet -> drop silently
}

InitBrokerState::~InitBrokerState() {
    discovery_timer_.cancel();
    expire_timer_.cancel();
}

}
