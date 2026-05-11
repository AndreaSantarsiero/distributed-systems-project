#include "common/protocol/broker_message.hpp"

#include "broker/protocol/message_handler.hpp"
#include "common/utils/serialization.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace chat::broker {

BrokerMessage::~BrokerMessage(){};

std::size_t serialize_entry(SerializedOStream& serializer, const Entry& e) {
    serializer.serialize_numeric(e.epoch());
    serializer.serialize_numeric(e.index());
    serializer.serialize_numeric(e.sender());
    serializer.serialize_numeric(e.req_id());
    serializer.serialize_numeric(static_cast<uint8_t>(e.type()));
    switch(e.type()) {
        case Entry::Type::MSG: {
            const auto data = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(e.data());
            auto [broker, client] = data.sender();
            serializer.serialize_numeric(broker);
            serializer.serialize_numeric(client);
            uint16_t size = data.message().size();
            serializer.serialize_numeric(size);
            serializer.serialize_indexed(data.message(), size);
            break;
        }
        case Entry::Type::JOIN: {
            const auto data = std::get<static_cast<uint8_t>(Entry::Type::JOIN)>(e.data());
            serializer.serialize_numeric(data.uuid());
            uint16_t size = data.address().size();
            serializer.serialize_numeric(size);
            serializer.serialize_indexed(data.address(), size);
            serializer.serialize_numeric(data.port());
            break;
        }
        case Entry::Type::LEAVE: {
            const auto data = std::get<static_cast<uint8_t>(Entry::Type::LEAVE)>(e.data());
            serializer.serialize_numeric(data);
            break;
        }
    }
    return e.serialized_size();
}

SendReqMessage::SendReqMessage(uint64_t uuid, uint64_t req_id, uint64_t last_acked, ChatMessage msg)
: uuid_(uuid)
, req_id_(req_id)
, last_acked_(last_acked)
, msg_(msg) {}

void SendReqMessage::get_handled(MessageHandler& handler) const {
    handler.on_sendreq(*this);
}

std::size_t SendReqMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::SEND_REQ;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(uuid_);
    serializer.serialize_numeric(req_id_);
    serializer.serialize_numeric(last_acked_);
    auto [broker, client] = msg_.sender();
    serializer.serialize_numeric(broker);
    serializer.serialize_numeric(client);
    uint16_t size = msg_.message().size();
    serializer.serialize_numeric(size);
    serializer.serialize_indexed(msg_.message(), size);
    return sizeof(id) + sizeof(uuid_) + sizeof(req_id_) + sizeof(last_acked_) + sizeof(broker) + sizeof(client) + sizeof(size) + sizeof(std::string::value_type)*size;
}

uint64_t SendReqMessage::uuid() const {
    return uuid_;
}

uint64_t SendReqMessage::req_id() const {
    return req_id_;
}

uint64_t SendReqMessage::last_acked() const {
    return last_acked_;
}

ChatMessage SendReqMessage::msg() const {
    return msg_;
}

SendReqMessage::~SendReqMessage(){};

LogAppendMessage::LogAppendMessage(uint64_t leader_uuid, uint64_t current_epoch, uint64_t latest_committed, std::vector<Entry>&& to_append)
: leader_uuid_(leader_uuid)
, current_epoch_(current_epoch)
, latest_committed_(latest_committed)
, to_append_(std::move(to_append)) {}

void LogAppendMessage::get_handled(MessageHandler& handler) const {
    handler.on_logappend(*this);
}

std::size_t LogAppendMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::LOG_APPEND;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(leader_uuid_);
    serializer.serialize_numeric(current_epoch_);
    serializer.serialize_numeric(latest_committed_);
    uint16_t entries_size = to_append_.size();
    serializer.serialize_numeric(entries_size);
    std::size_t payload_size = 0;
    for(auto& e : to_append_) {
        payload_size += serialize_entry(serializer, e);
    }
    return sizeof(id) + sizeof(leader_uuid_) + sizeof(current_epoch_) + sizeof(latest_committed_) + sizeof(entries_size) + payload_size;
}

uint64_t LogAppendMessage::leader_uuid() const {
    return leader_uuid_;
}

uint64_t LogAppendMessage::current_epoch() const {
    return current_epoch_;
}

uint64_t LogAppendMessage::latest_committed() const {
    return latest_committed_;
}

const std::vector<Entry>& LogAppendMessage::to_append() const {
    return to_append_;
}

LogAppendMessage::~LogAppendMessage(){};

LogAckMessage::LogAckMessage(uint64_t uuid, uint64_t last_acked, uint64_t epoch, uint64_t index) 
: uuid_(uuid)
, last_acked_(last_acked)
, epoch_(epoch)
, index_(index) {}

void LogAckMessage::get_handled(MessageHandler& handler) const {
    handler.on_logack(*this);
}

std::size_t LogAckMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::LOG_ACK;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(uuid_);
    serializer.serialize_numeric(last_acked_);
    serializer.serialize_numeric(epoch_);
    serializer.serialize_numeric(index_);    
    return sizeof(id) + sizeof(uuid_) + sizeof(last_acked_) + sizeof(epoch_) + sizeof(index_);
}

uint64_t LogAckMessage::uuid() const {
    return uuid_;
}

uint64_t LogAckMessage::last_acked() const {
    return last_acked_;
}

uint64_t LogAckMessage::epoch() const {
    return epoch_;
}

uint64_t LogAckMessage::index() const { 
    return index_;
}

LogAckMessage::~LogAckMessage(){};

LogCommitMessage::LogCommitMessage(uint64_t leader_uuid, uint64_t epoch, uint64_t index) 
: leader_uuid_(leader_uuid)
, epoch_(epoch)
, index_(index) {}

void LogCommitMessage::get_handled(MessageHandler& handler) const {
    handler.on_logcommit(*this);
}

std::size_t LogCommitMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::LOG_COMMIT;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(leader_uuid_);
    serializer.serialize_numeric(epoch_);
    serializer.serialize_numeric(index_);    
    return sizeof(id) + sizeof(leader_uuid_) + sizeof(epoch_) + sizeof(index_);
}

uint64_t LogCommitMessage::leader_uuid() const {
    return leader_uuid_;
}

uint64_t LogCommitMessage::epoch() const {
    return epoch_;
}

uint64_t LogCommitMessage::index() const { 
    return index_;
}

LogCommitMessage::~LogCommitMessage(){};

RetransmitRequestMessage::RetransmitRequestMessage(uint64_t uuid, uint64_t epoch, uint64_t index)
: uuid_(uuid)
, epoch_(epoch)
, index_(index) {}

void RetransmitRequestMessage::get_handled(MessageHandler& handler) const {
    handler.on_retransmitreq(*this);
}

std::size_t RetransmitRequestMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::RETRANSMIT_REQ;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(uuid_);
    serializer.serialize_numeric(epoch_);
    serializer.serialize_numeric(index_);    
    return sizeof(id) + sizeof(uuid_) + sizeof(epoch_) + sizeof(index_);
}

uint64_t RetransmitRequestMessage::uuid() const {
    return uuid_;
}

uint64_t RetransmitRequestMessage::epoch() const {
    return epoch_;
}

uint64_t RetransmitRequestMessage::index() const { 
    return index_;
}

RetransmitRequestMessage::~RetransmitRequestMessage(){};

RetransmitMessage::RetransmitMessage(uint64_t leader_uuid, std::vector<Entry>&& retransmitted) 
: leader_uuid_(leader_uuid)
, retransmitted_(retransmitted) {}

void RetransmitMessage::get_handled(MessageHandler& handler) const {
    handler.on_retransmit(*this);
}

std::size_t RetransmitMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::RETRANSMIT_MSG;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(leader_uuid_);
    uint16_t entries_size = retransmitted_.size();
    serializer.serialize_numeric(entries_size);
    std::size_t payload_size = 0;
    for(auto& e : retransmitted_) {
        payload_size += serialize_entry(serializer, e);
    }
    return sizeof(id) + sizeof(leader_uuid_) + sizeof(entries_size) + payload_size;
}

uint64_t RetransmitMessage::leader_uuid() const {
    return leader_uuid_;
}

const std::vector<Entry>& RetransmitMessage::retransmitted() const {
    return retransmitted_;
};

RetransmitMessage::~RetransmitMessage(){};

RequestVoteMessage::RequestVoteMessage(uint64_t uuid, uint64_t term, uint64_t starting_index, uint64_t log_index) 
: uuid_(uuid)
, term_(term)
, starting_index_(starting_index)
, log_index_(log_index) {}

void RequestVoteMessage::get_handled(MessageHandler& handler) const {
    handler.on_requestvote(*this);
}

std::size_t RequestVoteMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::REQUEST_VOTE;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(uuid_);
    serializer.serialize_numeric(term_);
    serializer.serialize_numeric(starting_index_);
    serializer.serialize_numeric(log_index_);    
    return sizeof(id) + sizeof(uuid_) + sizeof(term_) + sizeof(starting_index_) + sizeof(log_index_);
}

uint64_t RequestVoteMessage::uuid() const {
    return uuid_;
}

uint64_t RequestVoteMessage::term() const {
    return term_;
}

uint64_t RequestVoteMessage::starting_index() const {
    return starting_index_;
}

uint64_t RequestVoteMessage::log_index() const {
    return log_index_;
}

RequestVoteMessage::~RequestVoteMessage(){}

VoteAckMessage::VoteAckMessage(uint64_t uuid, uint64_t term)
: uuid_(uuid)
, term_(term) {}

void VoteAckMessage::get_handled(MessageHandler& handler) const {
    handler.on_voteack(*this);
}

std::size_t VoteAckMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::VOTE_ACK;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(uuid_);
    serializer.serialize_numeric(term_);
    return sizeof(id) + sizeof(uuid_) + sizeof(term_);
}

uint64_t VoteAckMessage::uuid() const {
    return uuid_;
}

uint64_t VoteAckMessage::term() const {
    return term_;
}

VoteAckMessage::~VoteAckMessage(){};

ElectionKeepAliveMessage::ElectionKeepAliveMessage(uint64_t uuid) 
: uuid_(uuid) {}

void ElectionKeepAliveMessage::get_handled(MessageHandler& handler) const {
    handler.on_electionkeepalive(*this);
}

std::size_t ElectionKeepAliveMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::ELECTION_KA;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(uuid_);
    return sizeof(id) + sizeof(uuid_);
}

uint64_t ElectionKeepAliveMessage::uuid() const {
    return uuid_;
}

ElectionKeepAliveMessage::~ElectionKeepAliveMessage(){}

void DiscoveryMessage::get_handled(MessageHandler& handler) const {
    handler.on_discovery(*this);
}

std::size_t DiscoveryMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::DISCOVERY;
    serializer.serialize_numeric(id);
    return sizeof(id);
}

DiscoveryMessage::~DiscoveryMessage(){};

BrokerMapMessage::BrokerMapMessage(uint64_t assigned, uint64_t leader, uint64_t epoch, uint64_t starting, std::vector<NetDescriptor>&& map) 
: assigned_(assigned)
, leader_(leader)
, epoch_(epoch)
, starting_index_(starting)
, map_(map) {}

void BrokerMapMessage::get_handled(MessageHandler& handler) const {
    handler.on_map(*this);
}

std::size_t BrokerMapMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::MAP_SEND;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(assigned_);
    serializer.serialize_numeric(leader_);
    serializer.serialize_numeric(epoch_);
    serializer.serialize_numeric(starting_index_);
    uint16_t map_size = map_.size();
    serializer.serialize_numeric(map_size);
    std::size_t written = 0;
    for(auto& ref : map_) {
        serializer.serialize_numeric(ref.uuid());
        uint16_t size = ref.address().size();
        serializer.serialize_numeric(size);
        serializer.serialize_indexed(ref.address(), size);
        serializer.serialize_numeric(ref.port());
        written += sizeof(ref.uuid()) + sizeof(size) + sizeof(std::string::value_type) * size + sizeof(ref.port());
    }
    return sizeof(id) + sizeof(assigned_) + sizeof(leader_) + sizeof(epoch_) + sizeof(starting_index_) + sizeof(map_size) + written;
}

uint64_t BrokerMapMessage::assigned() const {
    return assigned_;
}

uint64_t BrokerMapMessage::leader() const {
    return leader_;
}

uint64_t BrokerMapMessage::epoch() const {
    return epoch_;
}

uint64_t BrokerMapMessage::starting() const {
    return starting_index_;
}

const std::vector<NetDescriptor>& BrokerMapMessage::map() const {
    return map_;
}

BrokerMapMessage::~BrokerMapMessage(){};

BrokerLeaveMessage::BrokerLeaveMessage(uint64_t uuid)
: uuid_(uuid) {}

void BrokerLeaveMessage::get_handled(MessageHandler& handler) const {
    handler.on_leave(*this);
}

std::size_t BrokerLeaveMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::BROKER_LEAVE;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(uuid_);
    return sizeof(id) + sizeof(uuid_);
}

uint64_t BrokerLeaveMessage::uuid() const {
    return uuid_;
}

BrokerLeaveMessage::~BrokerLeaveMessage(){}

EndQuiescenceMessage::EndQuiescenceMessage(uint64_t epoch)
: epoch_(epoch) {}

void EndQuiescenceMessage::get_handled(MessageHandler& handler) const {
    handler.on_endquiescence(*this);
}

std::size_t EndQuiescenceMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::END_QUIESCENCE;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(epoch_);
    return sizeof(id) + sizeof(epoch_);
}

uint64_t EndQuiescenceMessage::epoch() const {
    return epoch_;
}

EndQuiescenceMessage::~EndQuiescenceMessage(){}

ClientConnectionRequestMessage::ClientConnectionRequestMessage() {}

void ClientConnectionRequestMessage::get_handled(MessageHandler& handler) const {
    handler.on_clientconnreq(*this);
}

std::size_t ClientConnectionRequestMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::CLIENT_CONN_REQ;
    serializer.serialize_numeric(id);
    return sizeof(id);
}

ClientConnectionRequestMessage::~ClientConnectionRequestMessage() {}

ClientKeepAliveMessage::ClientKeepAliveMessage(uint64_t uuid, uint64_t oldest_req, uint64_t index) 
: client_uuid_(uuid)
, oldest_req_(oldest_req)
, latest_index_(index) {}

void ClientKeepAliveMessage::get_handled(MessageHandler& handler) const {
    handler.on_clientkeepalive(*this);
}

std::size_t ClientKeepAliveMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::CLIENT_KEEP_ALIVE;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(client_uuid_);
    serializer.serialize_numeric(oldest_req_);
    serializer.serialize_numeric(latest_index_);
    return sizeof(id) + sizeof(client_uuid_) + sizeof(oldest_req_) + sizeof(latest_index_);
}

uint64_t ClientKeepAliveMessage::client_uuid() const { 
    return client_uuid_;
}

uint64_t ClientKeepAliveMessage::oldest_req() const { 
    return oldest_req_;
}

uint64_t ClientKeepAliveMessage::latest_index() const { 
    return latest_index_;
}

ClientKeepAliveMessage::~ClientKeepAliveMessage() {}

ClientSendRequestMessage::ClientSendRequestMessage(uint64_t uuid, uint64_t req_id, std::string msg) 
: client_uuid_(uuid)
, req_id_(req_id)
, msg_(msg) {}

void ClientSendRequestMessage::get_handled(MessageHandler& handler) const {
    handler.on_clientsendreq(*this);
}

std::size_t ClientSendRequestMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::CLIENT_SEND_REQ;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(client_uuid_);
    serializer.serialize_numeric(req_id_);

    uint16_t size = msg_.size();
    serializer.serialize_numeric(size);
    serializer.serialize_indexed(msg_, size);
    return sizeof(id) + sizeof(client_uuid_) + sizeof(req_id_) + sizeof(size) + sizeof(std::string::value_type)*size;
}

uint64_t ClientSendRequestMessage::client_uuid() const { 
    return client_uuid_;
}

uint64_t ClientSendRequestMessage::req_id() const { 
    return req_id_;
}

std::string ClientSendRequestMessage::msg() const {
    return msg_;
}

ClientSendRequestMessage::~ClientSendRequestMessage() {}

ClientDisconnectionRequestMessage::ClientDisconnectionRequestMessage(uint64_t uuid) 
: client_uuid_(uuid) {}

void ClientDisconnectionRequestMessage::get_handled(MessageHandler& handler) const {
    handler.on_clientdisconnect(*this);
}

std::size_t ClientDisconnectionRequestMessage::serialize(std::vector<uint8_t>& buf) const {
    SerializedOStream serializer(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t id = (uint8_t) message_type::CLIENT_DISC_REQ;
    serializer.serialize_numeric(id);
    serializer.serialize_numeric(client_uuid_);
    return sizeof(id) + sizeof(client_uuid_);
}

uint64_t ClientDisconnectionRequestMessage::client_uuid() const {
    return client_uuid_;
}

ClientDisconnectionRequestMessage::~ClientDisconnectionRequestMessage() {}

} //namespace chat::broker