#include "leader_state.hpp"

#include <boost/asio/error.hpp>

#include "broker.hpp"

namespace chat::broker {

LeaderState::LeaderState(BrokerState&& base, uint64_t epoch, bool quiescent)
: BrokerState(std::move(base))
, epoch_(epoch)
, quiescent_(quiescent)
, next_uuid_counter_(broker().uuid() + 1)
, append_timer_(broker().context())
{
    // Ensure leader is in its own broker map
    broker_map().add(broker().uuid(), BrokerDescriptor(broker().uuid(), /*address=*/"", /*port=*/0));

    if (!quiescent_) {
        start_append_broadcast();
    }
}

uint64_t LeaderState::generate_uuid() {
    return next_uuid_counter_++;
}

void LeaderState::on_discovery(const DiscoveryMessage& msg) {
    (void) msg;
    // A new broker is requesting to join.
    // Reply with BrokerMapMessage containing assigned UUID and current broker map.
    uint64_t new_uuid = generate_uuid();
    auto sender = broker().last_sender();

    //TODO: build vector<BrokerDescriptor> from broker_map()
    //TODO: broker().send_to_endpoint(sender, BrokerMapMessage{new_uuid, broker().uuid(), std::move(descriptors)});
    //TODO: store pending join {new_uuid -> sender} to track the handshake
    (void) new_uuid;
    (void) sender;
}

void LeaderState::on_mapack(const MapAckMessage& msg) {
    //TODO: verify msg.uuid() matches a pending join
    //TODO: broadcast BrokerJoinMessage{msg.uuid(), sender_addr, sender_port}
    //TODO: add new broker to broker_map()
    //TODO: increment epoch_
    //TODO: check_quorum() -- may exit quiescence
    (void) msg;
}

void LeaderState::on_leave(const BrokerLeaveMessage& msg) {
    //TODO: remove broker from broker_map()
    //TODO: broadcast BrokerLeaveMessage to all
    //TODO: increment epoch_
    //TODO: if broker_map().size() < MIN_BROKERS_FOR_OPERATION -> enter_quiescence()
    (void) msg;
}

void LeaderState::on_newmessage(const NewChatMessage& msg) {
    if (quiescent_) return;
    //TODO: add to pending message queue, will be broadcast on next append cycle
    (void) msg;
}

void LeaderState::on_logack(const LogAckMessage& msg) {
    if (quiescent_) return;
    //TODO: track ack, check majority, commit if threshold met
    (void) msg;
}

void LeaderState::on_retransmitreq(const RetransmitRequestMessage& msg) {
    //TODO: send RetransmitMessage with entries from requested index
    (void) msg;
}

void LeaderState::start_append_broadcast() {
    //TODO: broadcast LogAppendMessage with uncommitted entries (or empty as keepalive)

    append_timer_.expires_after(APPEND_T);
    append_timer_.async_wait([this](boost::system::error_code ec) {
        if (ec == boost::asio::error::operation_aborted) return;
        start_append_broadcast();
    });
}

void LeaderState::enter_quiescence() {
    quiescent_ = true;
    append_timer_.cancel();
}

void LeaderState::exit_quiescence_and_start_operation() {
    quiescent_ = false;
    epoch_++;

    //TODO: broadcast EndQuiescenceMessage{epoch_} to all workers
    start_append_broadcast();
}

void LeaderState::check_quorum() {
    if (quiescent_ && broker_map().size() >= MIN_BROKERS_FOR_OPERATION) {
        exit_quiescence_and_start_operation();
    }
}

LeaderState::~LeaderState() {
    append_timer_.cancel();
}

}
