#include "log_state.hpp"
#include <cstdint>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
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

LogState::LogState(uint64_t epoch, uint64_t index) 
: created_epoch_(epoch)
, starting_index_(index)
, latest_epoch_(epoch)
, latest_log_epoch_(epoch)
, latest_log_index_(index) 
, latest_committed_(starting_index_){
    log_[epoch] = std::vector<Entry>();
    spans_[epoch] = std::pair(starting_index_+1, 0);
}

LogStatus LogState::append_message(Entry entry) {
    if(entry.epoch() < latest_log_epoch_ || entry.index() != latest_log_index_ + 1) return LogStatus::OUT_OF_SEQUENCE;
    log_[entry.epoch()].emplace_back(entry);
    spans_[entry.epoch()].second++;
    latest_log_epoch_ = entry.epoch();
    latest_log_index_++;
    return LogStatus::OK;
}

LogStatus LogState::commit_message(uint64_t index) {
    if(index != latest_committed_ + 1) return LogStatus::OUT_OF_SEQUENCE;
    latest_committed_++;
    return LogStatus::OK;
}

std::vector<Entry> LogState::get_all_since(uint64_t index) const {
    if(index <= starting_index_ || index > latest_log_index_) return std::vector<Entry>();
    std::vector<Entry> res;
    auto epoch = get_epoch(index);
    std::cout << epoch << std::endl;
    const auto& [starting, len] = spans_.at(epoch);
    auto offset = index - starting;
    res.insert(res.end(), log_.at(epoch).begin() + offset, log_.at(epoch).end());
    for(std::size_t e = epoch + 1; e <= latest_epoch_; e++) {
        res.insert(res.end(), log_.at(e).begin(), log_.at(e).end());
    } 
    return res;
}

void LogState::new_epoch(uint64_t epoch) {
    if (epoch <= latest_epoch_) throw std::logic_error("Cannot go back in epochs."); // FIX: reversed condition
    for(std::size_t e = latest_epoch_+1; e <= epoch; e++){
        log_[e] = std::vector<Entry>();
        spans_[e] = std::pair(latest_log_index_ + 1, 0);
    }
    latest_epoch_ = epoch;
}

std::optional<Entry> LogState::get_index(uint64_t index) const {
    if(index <= starting_index_ || index > latest_log_index_) return std::nullopt;
    auto epoch = get_epoch(index);
    if(epoch == UINT64_MAX) return std::nullopt;
    const auto& [start, len] = spans_.at(epoch);
    const auto& ref = log_.at(epoch).at(index-start);
    return Entry(ref);
}

uint64_t LogState::get_epoch(uint64_t index) const {
    if(index <= starting_index_ || index > latest_log_index_) return UINT64_MAX;
    //Binary search.
    std::size_t low = created_epoch_, high = latest_epoch_;
    while(low <= high) {
        auto mid = low + (high - low) / 2;
        const auto& [start, len] = spans_.at(mid);
        if(len > 0 && start <= index && start + len > index) {
            return mid;
        }
        if(start <= index) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    }
    return UINT64_MAX;
}

uint64_t LogState::current_epoch() const {
    return latest_epoch_;
}

uint64_t LogState::next_index() const { 
    return latest_log_index_ + 1;
}

uint64_t LogState::latest_log_epoch() const {
    return latest_log_epoch_;
}

uint64_t LogState::latest_log_index() const{
    return latest_log_index_;
}

uint64_t LogState::latest_committed() const{
    return latest_committed_;
}

}