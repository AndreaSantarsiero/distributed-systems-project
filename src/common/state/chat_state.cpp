#include "chat_state.hpp"
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace chat {

Entry::Entry(uint64_t epoch, uint64_t index, ChatMessage msg) 
: epoch_(epoch), index_(index), msg_(msg) {}

std::size_t Entry::serialized_size() const {
    return sizeof(epoch_) + sizeof(index_) + sizeof(uint16_t) + msg_.size();
}

uint64_t Entry::epoch() const {
    return epoch_;
}

uint64_t Entry::index() const {
    return index_;
}

ChatMessage Entry::msg() const {
    return msg_;
}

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

std::vector<ChatMessage> EpochChat::get_all() const {
    return std::vector<ChatMessage>(chat_.begin(), chat_.end());
}

uint64_t EpochChat::latest_index() const {
    return next_ - 1;
}

ChatState::ChatState(uint64_t epoch) 
: created_epoch_(epoch), latest_epoch_(epoch){
    epochs_.emplace(epoch, EpochChat());
}

ChatStatus ChatState::append_message(uint64_t epoch, uint64_t index, const ChatMessage& message) {
    if(epoch >= latest_epoch_) return ChatStatus::OUT_OF_SEQUENCE;
    if(epochs_.find(epoch) == epochs_.end()) {
        epochs_.emplace(epoch, EpochChat());
    }
    auto& chat = epochs_.at(epoch);
    auto status = chat.append(index, message);
    return status;
}

std::vector<Entry> ChatState::get_all_since(uint64_t epoch, uint64_t index) {
    std::vector<Entry> res;
    if(epoch < created_epoch_ || epoch > latest_epoch_) return res;
    
    uint64_t epoch_i = epoch;
    if(epochs_.find(epoch_i) != epochs_.end()) {
        auto& chat = epochs_.at(epoch_i);
        for(uint64_t index_i = index; index_i < chat.latest_index(); index_i++) {
            if(auto msg = chat.get_index(index_i)) {
                res.emplace_back(Entry(epoch_i, index_i, *msg));
            }
        }
    }
    
    epoch_i++;
    while(epoch_i <= latest_epoch_){
        if(epochs_.find(epoch_i) != epochs_.end()) {
            uint64_t index_i = 0;
            for(auto& ref : epochs_.at(epoch_i).get_all()) {
                res.emplace_back(Entry(epoch_i, index_i, ref));
                index_i++;
            }
        }
        epoch_i++;
    }
    return res;
}

void ChatState::new_epoch(uint64_t epoch) {
    if (epoch < latest_epoch_) throw std::logic_error("Cannot go back in epochs."); // FIX: reversed condition
    latest_epoch_ = epoch;
    if(epochs_.find(epoch) == epochs_.end()) {
        epochs_.emplace(epoch, EpochChat());
    }
}

std::optional<ChatMessage> ChatState::get_index(uint64_t epoch, uint64_t index) const {
    if(epoch < created_epoch_ || epoch > latest_epoch_) return std::nullopt;
    auto it = epochs_.find(epoch);
    if(it == epochs_.end()) return std::nullopt;
    return it->second.get_index(index);
}

uint64_t ChatState::current_epoch() const {
    return latest_epoch_;
}

uint64_t ChatState::latest_index(uint64_t epoch) const {
    if(epoch < created_epoch_ || epoch > latest_epoch_) return 0; // Better safe than underflowing -1
    auto it = epochs_.find(epoch);
    if(it == epochs_.end()) return 0;
    return it->second.latest_index();
}

}