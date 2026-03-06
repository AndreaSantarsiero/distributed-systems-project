#include "broker_message.hpp"

#include "broker_message_handler.hpp"

namespace chat::broker::msg {

RequestVoteMessage::RequestVoteMessage(std::string voted_uuid, uint64_t term, uint64_t log_epoch, uint64_t log_index)
: voted_uuid_(voted_uuid), term_(term), latest_msg_epoch_(log_epoch), latest_msg_index_(log_index) {}

void RequestVoteMessage::get_handled(BrokerMessageHandler& handler) const {
    handler.on_requestvote(*this);
}

std::string RequestVoteMessage::voted_uuid() const {
    return voted_uuid_;
}

uint64_t RequestVoteMessage::term() const {
    return term_;
}

uint64_t RequestVoteMessage::latest_epoch() const {
    return latest_msg_epoch_;
}

uint64_t RequestVoteMessage::latest_index() const {
    return latest_msg_index_;
}

AppendMessageEntry::AppendMessageEntry(uint64_t index, ChatMessage msg) 
: index_(index), msg_(msg) {}

uint64_t AppendMessageEntry::index() const {
    return index_;
}

ChatMessage AppendMessageEntry::msg() const {
    return msg_;
}

LogAppendMessage::LogAppendMessage(uint64_t term, std::vector<AppendMessageEntry>&& to_append) 
: term_(term), to_append_(to_append) {}

void LogAppendMessage::get_handled(BrokerMessageHandler& handler) const {
    handler.on_logappend(*this);
}

uint64_t LogAppendMessage::term() const {
    return term_;
}

const std::vector<AppendMessageEntry>& LogAppendMessage::to_append() const {
    return to_append_;
}

LogAckMessage::LogAckMessage(std::string uuid, uint64_t index) 
: uuid_(uuid), index_(index) {}

void LogAckMessage::get_handled(BrokerMessageHandler& handler) const {
    handler.on_logack(*this);
}

std::string LogAckMessage::uuid() const {
    return uuid_;
}

uint64_t LogAckMessage::index() const {
    return index_;
}

LogCommitMessage::LogCommitMessage(uint64_t index)
: index_(index) {}

void LogCommitMessage::get_handled(BrokerMessageHandler& handler) const {
    handler.on_logcommit(*this);
}

uint64_t LogCommitMessage::index() const {
    return index_;
}

NewChatMessage::NewChatMessage(std::string uuid, ChatMessage msg)
: uuid_(uuid), msg_(msg) {}

void NewChatMessage::get_handled(BrokerMessageHandler& handler) const {
    handler.on_newmessage(*this);
}

std::string NewChatMessage::uuid() const {
    return uuid_;
}

ChatMessage NewChatMessage::msg() const {
    return msg_;
}

}