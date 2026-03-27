#include "init_state.hpp"

#include <boost/asio/error.hpp>
#include <iostream>
#include <random>

#include "broker.hpp"
#include "state/leader_state.hpp"
#include "state/worker_state.hpp"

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
        // no leader ever responded -> case 2
        handle_first_node();
    } else {
        // leader crashed during handshake -> restart discovery from scratch
        std::cerr << "[Init] Leader appears crashed during join handshake, restarting discovery\n";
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
    std::cerr << "[Init] No brokers found, becoming quiescent leader (uuid=1, epoch=0)\n";
    auto new_state = std::make_unique<LeaderState>(std::move(*this), /*epoch=*/0, /*quiescent=*/true);
    b.transition(std::move(new_state));
}

void InitBrokerState::on_discovery(const DiscoveryMessage& msg) {
    (void) msg;
    // we are not a leader, ignore discovery messages from other initializing brokers
}

void InitBrokerState::on_map(const BrokerMapMessage& msg) {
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

    std::cerr << "[Init] Received BrokerMap: assigned uuid=" << assigned_uuid_
              << ", leader=" << leader_uuid_
              << ", map size=" << broker_map().size() << "\n";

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

    std::cerr << "[Init] Join confirmed (uuid=" << assigned_uuid_
              << "), map size=" << broker_map().size() << "\n";

    if (broker_map().size() >= MIN_BROKERS_FOR_OPERATION) {
        // case 1: enough brokers for fault tolerance -> become worker
        auto& b = broker();
        auto new_state = std::make_unique<WorkerState>(std::move(*this), /*epoch=*/0);
        b.transition(std::move(new_state));
    } else {
        // case 3: not enough brokers yet -> wait for EndQuiescenceMessage
        std::cerr << "[Init] Waiting for quorum (need " << MIN_BROKERS_FOR_OPERATION
                  << ", have " << broker_map().size() << ")\n";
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

    std::cerr << "[Init] EndQuiescence received, starting as worker (epoch=" << msg.epoch() << ")\n";

    auto& b = broker();
    auto new_state = std::make_unique<WorkerState>(std::move(*this), msg.epoch());
    b.transition(std::move(new_state));
}

void InitBrokerState::on_requestvote(const RequestVoteMessage& msg) {
    (void) msg;
    // an election is in progress, but we cannot vote (no uuid, no log)
    // cancel expire timer in order to prevent false case 2
    expire_timer_.cancel();
}

void InitBrokerState::on_voteack(const VoteAckMessage& msg) {
    (void) msg;
}

void InitBrokerState::on_logappend(const LogAppendMessage& msg) {
    (void) msg;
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
    // client sent us a message but we're not operational yet -> drop silently
}

InitBrokerState::~InitBrokerState() {
    discovery_timer_.cancel();
    expire_timer_.cancel();
}

}
