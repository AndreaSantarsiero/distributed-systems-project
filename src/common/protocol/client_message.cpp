#include "common/protocol/client_message.hpp"

#include "client/protocol/message_handler.hpp"

#include "common/utils/serialization.hpp"
#include "common/log/client_entry.hpp"
#include <cstdint>

namespace chat::client {

std::size_t serialize_entry(SerializedOStream& serializer, const ClientEntry& e) {
    serializer.serialize_numeric(e.epoch());
    serializer.serialize_numeric(e.index());
    serializer.serialize_numeric(static_cast<uint8_t>(e.type()));
    switch(e.type()) {
        case ClientEntry::Type::MSG: {
            const auto data = e.data().value();
            auto [broker, client] = data.sender();
            serializer.serialize_numeric(broker);
            serializer.serialize_numeric(client);
            uint16_t msg_len = data.message().size();
            serializer.serialize_numeric(msg_len);
            serializer.serialize_indexed(data.message(), msg_len);
            break;
        }
        case ClientEntry::Type::IGNORE: {
            break;
        }
    }
    return e.serialized_size();
}

ClientMessage::~ClientMessage() = default;
    
ConnectionAckMessage::ConnectionAckMessage(uint64_t broker, uint64_t assigned, uint64_t committed)
: broker_uuid_(broker)
, assigned_uuid_(assigned)
, committed_index_(committed) {}

std::size_t ConnectionAckMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::CONN_ACK;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(broker_uuid_);
    serializer.serialize_numeric(assigned_uuid_);
    serializer.serialize_numeric(committed_index_);
    return sizeof(id) + sizeof(broker_uuid_) + sizeof(assigned_uuid_) + sizeof(committed_index_);
}

void ConnectionAckMessage::get_handled(MessageHandler& handler) const {
    handler.on_connectionack(*this);
}

uint64_t ConnectionAckMessage::broker() const {
    return broker_uuid_;
}

uint64_t ConnectionAckMessage::assigned_uuid() const {
    return assigned_uuid_;
}

uint64_t ConnectionAckMessage::committed_index() const { 
    return committed_index_;
}

ConnectionAckMessage::~ConnectionAckMessage() {}

SendRequestAckMessage::SendRequestAckMessage(uint64_t req_id, bool result) 
: req_id_(req_id)
, result_(result) {}

std::size_t SendRequestAckMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::SEND_REQ_ACK;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(req_id_);
    uint8_t res = result_;
    serializer.serialize_numeric(res);
    return sizeof(id) + sizeof(uint8_t) + sizeof(req_id_);
}

void SendRequestAckMessage::get_handled(MessageHandler& handler) const {
    handler.on_sendreqack(*this);
}

uint64_t SendRequestAckMessage::req_id() const {
    return req_id_;
}

bool SendRequestAckMessage::result() const {
    return result_;
}

SendRequestAckMessage::~SendRequestAckMessage() {}

CommittedSinceMessage::CommittedSinceMessage(uint64_t latest_index, uint64_t latest_acked, std::vector<ClientEntry>&& uncommitted)
: latest_index_(latest_index)
, latest_acked_req_(latest_acked)
, uncommitted_(uncommitted) {}

std::size_t CommittedSinceMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::COMMITTED_SINCE;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(latest_index_);
    serializer.serialize_numeric(latest_acked_req_);
    uint16_t len = uncommitted_.size();
    serializer.serialize_numeric(len);
    std::size_t written = 0;
    for(auto& ref : uncommitted_) {
        written += serialize_entry(serializer, ref);
    }
    return sizeof(id) + +sizeof(latest_acked_req_) + sizeof(latest_index_) + sizeof(len) + written;
}

void CommittedSinceMessage::get_handled(MessageHandler& handler) const {
    handler.on_commsince(*this);
}

uint64_t CommittedSinceMessage::latest_acked() const {
    return latest_acked_req_;
}

uint64_t CommittedSinceMessage::latest_index() const {
    return latest_index_;
}

const std::vector<ClientEntry>& CommittedSinceMessage::uncommitted() const {
    return uncommitted_;
}
CommittedSinceMessage::~CommittedSinceMessage() {}

} //namespace chat::client