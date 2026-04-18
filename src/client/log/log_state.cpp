#include "client/log/log_state.hpp"

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace chat::client {

ClientEntry::ClientEntry(uint64_t epoch, uint64_t index, ClientEntryData data) 
: epoch_(epoch), index_(index), data_(data) {}

std::size_t ClientEntry::serialized_size() const {
    std::size_t data_length = 0;
    switch(type()) {
    case Type::MSG:
        data_length = sizeof(uint16_t) + data_.value().length();
        break;
    case Type::IGNORE:
        data_length = 0;
        break;
    }
    return sizeof(epoch_) + sizeof(index_) + sizeof(uint8_t) + data_length;
}

uint64_t ClientEntry::epoch() const {
    return epoch_;
}

uint64_t ClientEntry::index() const {
    return index_;
}

ClientEntry::Type ClientEntry::type() const {
    if(data_.has_value()) return ClientEntry::Type::MSG;
    else return ClientEntry::Type::IGNORE;
}

ClientEntryData ClientEntry::data() const {
    return data_;
}

ClientLogState::ClientLogState(uint64_t epoch, uint64_t index) 
: created_epoch_(epoch)
, starting_index_(index)
, latest_epoch_(epoch)
, latest_log_epoch_(epoch)
, latest_log_index_(index) 
, latest_committed_(starting_index_){
    log_[epoch] = std::vector<ClientEntry>();
    spans_[epoch] = std::pair(starting_index_+1, 0);
}

LogStatus ClientLogState::append_message(ClientEntry entry) {
    if(entry.epoch() < latest_log_epoch_ || entry.index() != latest_log_index_ + 1) return LogStatus::OUT_OF_SEQUENCE;
    log_[entry.epoch()].emplace_back(entry);
    spans_[entry.epoch()].second++;
    latest_log_epoch_ = entry.epoch();
    latest_log_index_++;
    return LogStatus::OK;
}

LogStatus ClientLogState::commit_message(uint64_t index) {
    if(index != latest_committed_ + 1) return LogStatus::OUT_OF_SEQUENCE;
    latest_committed_++;
    return LogStatus::OK;
}

std::vector<ClientEntry> ClientLogState::get_all_since(uint64_t index) const {
    if(index <= starting_index_ || index > latest_log_index_) return std::vector<ClientEntry>();
    std::vector<ClientEntry> res;
    auto epoch = get_epoch(index);
    const auto& [starting, len] = spans_.at(epoch);
    auto offset = index - starting;
    res.insert(res.end(), log_.at(epoch).begin() + offset, log_.at(epoch).end());
    for(std::size_t e = epoch + 1; e <= latest_epoch_; e++) {
        res.insert(res.end(), log_.at(e).begin(), log_.at(e).end());
    } 
    return res;
}

void ClientLogState::new_epoch(uint64_t epoch) {
    if (epoch <= latest_epoch_) throw std::logic_error("Cannot go back in epochs."); // FIX: reversed condition
    for(std::size_t e = latest_epoch_+1; e <= epoch; e++){
        log_[e] = std::vector<ClientEntry>();
        spans_[e] = std::pair(latest_log_index_ + 1, 0);
    }
    latest_epoch_ = epoch;
}

std::optional<ClientEntry> ClientLogState::get_index(uint64_t index) const {
    if(index <= starting_index_ || index > latest_log_index_) return std::nullopt;
    auto epoch = get_epoch(index);
    if(epoch == UINT64_MAX) return std::nullopt;
    const auto& [start, len] = spans_.at(epoch);
    const auto& ref = log_.at(epoch).at(index-start);
    return ClientEntry(ref);
}

uint64_t ClientLogState::get_epoch(uint64_t index) const {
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

uint64_t ClientLogState::current_epoch() const {
    return latest_epoch_;
}

uint64_t ClientLogState::next_index() const { 
    return latest_log_index_ + 1;
}

uint64_t ClientLogState::latest_log_epoch() const {
    return latest_log_epoch_;
}

uint64_t ClientLogState::latest_log_index() const {
    return latest_log_index_;
}

uint64_t ClientLogState::latest_committed() const {
    return latest_committed_;
}

}