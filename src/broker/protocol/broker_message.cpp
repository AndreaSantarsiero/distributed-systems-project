#include "broker_message.hpp"

#include "message_handler.hpp"
#include <cstdint>
#include <vector>

namespace chat::broker {

Entry::Entry(uint64_t epoch, uint64_t index, ChatMessage msg) 
: epoch_(epoch), index_(index), msg_(msg) {}

uint64_t Entry::epoch() const {
    return epoch_;
}

uint64_t Entry::index() const {
    return index_;
}

ChatMessage Entry::msg() const {
    return msg_;
}

NewChatMessage::NewChatMessage(uint64_t uuid, ChatMessage msg)
: uuid_(uuid), msg_(msg) {}

void NewChatMessage::get_handled(MessageHandler& handler) const {
    handler.on_newmessage(*this);
}

void NewChatMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO;
}

uint64_t NewChatMessage::uuid() const {
    return uuid_;
}

ChatMessage NewChatMessage::msg() const {
    return msg_;
}

LogAppendMessage::LogAppendMessage(std::vector<Entry>&& to_append)
: to_append_(to_append) {}

void LogAppendMessage::get_handled(MessageHandler& handler) const {
    handler.on_logappend(*this);
}

void LogAppendMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO;
}

const std::vector<Entry>& LogAppendMessage::to_append() const {
    return to_append_;
}

LogAckMessage::LogAckMessage(uint64_t uuid, uint64_t epoch, uint64_t index) 
: uuid_(uuid), epoch_(epoch), index_(index) {}



uint64_t LogAckMessage::uuid() const {
    return uuid_;
}

uint64_t LogAckMessage::epoch() const {
    return epoch_;
}

uint64_t LogAckMessage::index() const { 
    return index_;
}

LogCommitMessage::LogCommitMessage(uint64_t epoch, uint64_t index) 
: epoch_(epoch), index_(index) {}

void LogCommitMessage::get_handled(MessageHandler& handler) const {
    handler.on_logcommit(*this);
}

void LogCommitMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO;
}

uint64_t LogCommitMessage::epoch() const {
    return epoch_;
}

uint64_t LogCommitMessage::index() const { 
    return index_;
}


RetransmitRequestMessage::RetransmitRequestMessage(uint64_t uuid, uint64_t epoch, uint64_t index)
: uuid_(uuid), epoch_(epoch), index_(index) {}

void RetransmitRequestMessage::get_handled(MessageHandler& handler) const {
    handler.on_retransmitreq(*this);
}

void RetransmitRequestMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO;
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

RetransmitMessage::RetransmitMessage(std::vector<Entry>&& retransmitted) 
: retransmitted_(retransmitted) {}

void RetransmitMessage::get_handled(MessageHandler& handler) const {
    handler.on_retransmit(*this);
}

void RetransmitMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO;
}

const std::vector<Entry>& RetransmitMessage::retransmitted() const {
    return retransmitted_;
};

RequestVoteMessage::RequestVoteMessage(uint64_t uuid, uint64_t term, uint64_t log_epoch, uint64_t log_index) 
: uuid_(uuid), term_(term), log_epoch_(log_epoch), log_index_(log_index) {}

void RequestVoteMessage::get_handled(MessageHandler& handler) const {
    handler.on_requestvote(*this);
}

void RequestVoteMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO;
}

uint64_t RequestVoteMessage::uuid() const {
    return uuid_;
}

uint64_t RequestVoteMessage::term() const {
    return term_;
}

uint64_t RequestVoteMessage::log_epoch() const {
    return log_epoch_;
}

uint64_t RequestVoteMessage::log_index() const {
    return log_index_;
}

VoteAckMessage::VoteAckMessage(uint64_t uuid, uint64_t term)
: uuid_(uuid), term_(term) {}

void VoteAckMessage::get_handled(MessageHandler& handler) const {
    handler.on_voteack(*this);
}

void VoteAckMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO
}

uint64_t VoteAckMessage::uuid() const {
    return uuid_;
}

uint64_t VoteAckMessage::term() const {
    return term_;
}

void DiscoveryMessage::get_handled(MessageHandler& handler) const {
    handler.on_discovery(*this);
}

void DiscoveryMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO
}


BrokerMapMessage::BrokerMapMessage(uint64_t assigned, uint64_t leader, std::vector<BrokerDescriptor>&& map) 
: assigned_(assigned), leader_(leader), map_(map) {}

void BrokerMapMessage::get_handled(MessageHandler& handler) const {
    handler.on_map(*this);
}

void BrokerMapMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO
}

uint64_t BrokerMapMessage::assigned() const {
    return assigned_;
}

uint64_t BrokerMapMessage::leader() const {
    return leader_;
}

const std::vector<BrokerDescriptor>& BrokerMapMessage::map() const {
    return map_;
}

MapAckMessage::MapAckMessage(uint64_t uuid)
: uuid_(uuid) {}

void MapAckMessage::get_handled(MessageHandler& handler) const {
    handler.on_mapack(*this);
}

void MapAckMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO
}

uint64_t MapAckMessage::uuid() const {
    return uuid_;
}

BrokerJoinMessage::BrokerJoinMessage(uint64_t uuid, std::string addr, uint16_t port)
: uuid_(uuid), addr_(addr), port_(port) {}

void BrokerJoinMessage::get_handled(MessageHandler& handler) const {
    handler.on_join(*this);
}

void BrokerJoinMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO
}

uint64_t BrokerJoinMessage::uuid() const {
    return uuid_;
}

const std::string& BrokerJoinMessage::addr() const {
    return addr_;
}

uint16_t BrokerJoinMessage::port() const {
    return port_;
}

BrokerLeaveMessage::BrokerLeaveMessage(uint64_t uuid)
: uuid_(uuid) {}

void BrokerLeaveMessage::get_handled(MessageHandler& handler) const {
    handler.on_leave(*this);
}

void BrokerLeaveMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO
}

uint64_t BrokerLeaveMessage::uuid() const {
    return uuid_;
}

EndQuiescenceMessage::EndQuiescenceMessage(uint64_t epoch)
: epoch_(epoch) {}

void EndQuiescenceMessage::get_handled(MessageHandler& handler) const {
    handler.on_endquiescence(*this);
}

void EndQuiescenceMessage::serialize(std::vector<uint8_t>& buf) const {
    //TODO
}

uint64_t EndQuiescenceMessage::epoch() const {
    return epoch_;
}

}