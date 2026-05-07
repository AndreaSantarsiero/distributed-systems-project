#include "chat_message.hpp"
#include <cstdint>

namespace chat {

ChatMessage::ChatMessage(std::string message, uint64_t broker, uint64_t client) 
: message_(message)
, client_(broker, client) {}

std::pair<uint64_t, uint64_t> ChatMessage::sender() const {
    return client_;
}

const std::string& ChatMessage::message() const {
    return message_;
}

} //namespace chat