#include "chat_state.hpp"
#include <cstdint>
#include <stdexcept>

namespace chat {

EpochChat::EpochChat() : next_(0) {}

ChatStatus EpochChat::append(uint64_t index, const ChatMessage& message) {
    if(index != next_) return ChatStatus::OUT_OF_SEQUENCE;
    next_++;
    chat_.emplace_back(message);
    return ChatStatus::OK;
}

std::optional<ChatMessage> EpochChat::get_index(uint64_t index) const {
    if(index >= next_) return std::nullopt;
    else return chat_.at(index);
}

uint64_t EpochChat::latest_index() const {
    return next_ - 1;
}

ChatState::ChatState(uint64_t epoch) 
: created_epoch_(epoch), latest_epoch_(epoch){}

ChatStatus ChatState::append_message(uint64_t epoch, uint64_t index, const ChatMessage& message) {
    if(epoch >= latest_epoch_) return ChatStatus::OUT_OF_SEQUENCE;
    auto& chat = epochs_.at(epoch);
    auto status = chat.append(index, message);
    return status;
}

void ChatState::new_epoch(uint64_t epoch) {
    if (epoch > latest_epoch_) throw std::logic_error("Cannot go back in epochs.");
    latest_epoch_ = epoch;
}

std::optional<ChatMessage> ChatState::get_index(uint64_t epoch, uint64_t index) const {
    if(epoch < created_epoch_ || epoch > latest_epoch_) return std::nullopt;
    auto& chat = epochs_.at(epoch);
    return chat.get_index(index);
}

uint64_t ChatState::current_epoch() const {
    return latest_epoch_;
}

uint64_t ChatState::latest_index(uint64_t epoch) const {
    if(epoch < created_epoch_ || epoch > latest_epoch_) return -1;
    auto& chat = epochs_.at(epoch);
    return chat.latest_index();
}

}