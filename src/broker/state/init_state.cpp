#include "init_state.hpp"

#include <boost/asio/error.hpp>
#include <random>

#include "broker.hpp"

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
    broker().send_broadcast(DiscoveryMessage{});

    discovery_timer_.expires_after(DISCOVERY_T);
    discovery_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        start_discovery_broadcast();
    });
}

void InitBrokerState::reset_expire_timer() {
    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<long> dist(
        DISCOVERY_EXPIRE_MIN.count(), DISCOVERY_EXPIRE_MAX.count());

    expire_timer_.expires_after(std::chrono::milliseconds(dist(rng)));
    expire_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        on_discovery_expired();
    });
}

void InitBrokerState::on_discovery_expired() {
    discovery_timer_.cancel();

    if (!map_received_) {
        handle_first_node();
    } else {
        // Leader crashed during handshake -- restart discovery from scratch
        map_received_ = false;
        assigned_uuid_ = 0;
        start_discovery_broadcast();
        reset_expire_timer();
    }
}

void InitBrokerState::handle_first_node() {
    // Case 2: no broker present, become leader of epoch 0 (quiescent)
    //TODO: broker().transition(std::make_unique<LeaderState>(broker(), /*epoch=*/0, /*quiescent=*/true));
}

void InitBrokerState::on_discovery(const DiscoveryMessage& msg) {
    (void) msg;
    // We are not a leader, ignore discovery messages from other initializing brokers
}

void InitBrokerState::on_map(const BrokerMapMessage& msg) {
    // Case 1/3: leader responded with broker map and assigned UUID
    discovery_timer_.cancel();
    expire_timer_.cancel();

    assigned_uuid_ = msg.assigned();
    broker().set_uuid(assigned_uuid_);

    //TODO: rebuild broker_map() from msg.map()
    //TODO: send MapAckMessage to leader using broker().send_to(leader_descriptor, MapAckMessage{assigned_uuid_})

    map_received_ = true;
    reset_expire_timer();
}

void InitBrokerState::on_join(const BrokerJoinMessage& msg) {
    if (!map_received_ || msg.uuid() != assigned_uuid_) return;

    // Our join was confirmed by the leader
    expire_timer_.cancel();
    discovery_timer_.cancel();

    //TODO: check if broker_map().size() >= 3
    //  if yes (Case 1): broker().transition(std::make_unique<WorkerState>(broker()));
    //  if no  (Case 3): enter quiescence -- wait for EndQuiescenceMessage
}

void InitBrokerState::on_endquiescence(const EndQuiescenceMessage& msg) {
    // Case 3 resolution: leader signals enough brokers joined
    expire_timer_.cancel();
    discovery_timer_.cancel();

    //TODO: broker().transition(std::make_unique<WorkerState>(broker(), msg.epoch()));
    (void) msg;
}

void InitBrokerState::on_requestvote(const RequestVoteMessage& msg) {
    (void) msg;
    // Network already has an active election -- stop discovery and participate
    discovery_timer_.cancel();
    expire_timer_.cancel();
    //TODO: broker().transition(std::make_unique<WorkerState>(broker()));
    //      then forward the vote request to the new state
}

void InitBrokerState::on_logappend(const LogAppendMessage& msg) {
    (void) msg;
    // Network already has an active leader -- stop discovery
    discovery_timer_.cancel();
    expire_timer_.cancel();
    //TODO: broker().transition(std::make_unique<WorkerState>(broker()));
    //      then forward the append to the new state
}

InitBrokerState::~InitBrokerState() {
    discovery_timer_.cancel();
    expire_timer_.cancel();
}

}
