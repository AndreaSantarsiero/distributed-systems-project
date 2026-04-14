#include "log_state.hpp"
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

namespace chat::broker {

Entry::Entry(uint64_t epoch, uint64_t index, EntryData data) 
: epoch_(epoch), index_(index), data_(data) {}

std::size_t Entry::serialized_size() const {
    std::size_t data_length = 0;
    switch(type()) {
    case Type::MSG:
        data_length = sizeof(uint16_t) + std::get<(uint8_t)Type::MSG>(data_).length();
        break;
    case Type::JOIN:
        data_length = sizeof(uint64_t) + sizeof(uint16_t) + std::get<(uint8_t)Type::JOIN>(data_).address().length() + sizeof(uint16_t);
        break;
    case Type::LEAVE:
        data_length = sizeof(uint64_t);
        break;
    }
    return sizeof(epoch_) + sizeof(index_) + sizeof(uint8_t) + data_length;
}

uint64_t Entry::epoch() const {
    return epoch_;
}

uint64_t Entry::index() const {
    return index_;
}

Entry::Type Entry::type() const {
    return static_cast<Entry::Type>(data_.index());
}

EntryData Entry::data() const {
    return data_;
}

EpochLog::EpochLog() : next_(0) {}

LogStatus EpochLog::append(uint64_t index, const EntryData& message) {
    if(index != next_) return LogStatus::OUT_OF_SEQUENCE;
    next_++;
    chat_.emplace_back(message);
    return LogStatus::OK;
}

std::optional<EntryData> EpochLog::get_index(uint64_t index) const {
    if(index >= next_) return std::nullopt;
    else return chat_.at(index);
}

std::vector<EntryData> EpochLog::get_all() const {
    return std::vector<EntryData>(chat_.begin(), chat_.end());
}

uint64_t EpochLog::latest_index() const {
    return next_ - 1;
}

LogState::LogState(uint64_t epoch) 
: created_epoch_(epoch), latest_epoch_(epoch), latest_log_epoch_(epoch), latest_log_index_(-1){
    epochs_.emplace(epoch, EpochLog());
}

LogStatus LogState::append_message(Entry entry) {
    if(entry.epoch() < created_epoch_ || entry.epoch() > latest_epoch_) return LogStatus::OUT_OF_SEQUENCE;
    auto& chat = epochs_.at(entry.epoch());
    auto status = chat.append(entry.index(), entry.data());
    if(entry.epoch()>latest_log_epoch_){
        latest_log_epoch_ = entry.epoch();
        latest_log_index_ = entry.index();
    } else if (entry.epoch() == latest_log_epoch_ && entry.index() > latest_log_index_) {
        latest_log_index_ = entry.index();
    }
    return status;
}

std::vector<Entry> LogState::get_all_since(uint64_t epoch, uint64_t index) {
    std::vector<Entry> res;
    if(epoch < created_epoch_ || epoch > latest_epoch_) return res;
    
    uint64_t epoch_i = epoch;
    if(epochs_.find(epoch_i) != epochs_.end()) {
        auto& chat = epochs_.at(epoch_i);
        for(uint64_t index_i = index; index_i <= chat.latest_index(); index_i++) {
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

void LogState::new_epoch(uint64_t epoch) {
    if (epoch <= latest_epoch_) throw std::logic_error("Cannot go back in epochs."); // FIX: reversed condition
    for(std::size_t e = latest_epoch_ + 1; e <= epoch; e++) {
        epochs_.emplace(e, EpochLog());
    }
    latest_epoch_ = epoch;
}

std::optional<EntryData> LogState::get_index(uint64_t epoch, uint64_t index) const {
    if(epoch < created_epoch_ || epoch > latest_epoch_) return std::nullopt;
    auto it = epochs_.find(epoch);
    if(it == epochs_.end()) return std::nullopt;
    return it->second.get_index(index);
}

uint64_t LogState::current_epoch() const {
    return latest_epoch_;
}

uint64_t LogState::latest_index(uint64_t epoch) const {
    if(epoch < created_epoch_ || epoch > latest_epoch_) return 0; // Better safe than underflowing -1
    auto it = epochs_.find(epoch);
    if(it == epochs_.end()) return 0;
    return it->second.latest_index();
}

uint64_t LogState::latest_log_epoch() const {
    return latest_log_epoch_;
}

uint64_t LogState::latest_log_index() const{
    return latest_log_index_;
}

}