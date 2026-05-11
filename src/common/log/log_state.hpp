#ifndef UTILS_LOG_STATE_H
#define UTILS_LOG_STATE_H

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace chat {

template<typename T>
concept entry = requires(T t)
{
    std::is_same<decltype(t.epoch()), uint64_t>();
    std::is_same<decltype(t.index()), uint64_t>();
    std::is_same<decltype(t.serialized_size()), std::size_t>();
};

enum class LogStatus : uint8_t {
    OK,
    OUT_OF_SEQUENCE,
};

template<entry Entry>
class LogState {
    public:
        //New one is blank state.
        LogState(uint64_t epoch, uint64_t index);
        //No copy constructor.
        LogState(const LogState &other) = delete;
        LogState &operator=(LogState& other) = delete;
        //Only moved.
        LogState(LogState &&) = default;
        LogState &operator=(LogState &&) = default;
        //Access.
        LogStatus append_message(Entry entry);
        LogStatus commit_message(uint64_t);
        std::vector<Entry> get_all_since(uint64_t index) const;
        void first_index(uint64_t first_index);
        void new_epoch(uint64_t epoch);
        std::optional<Entry> get_index(uint64_t index) const;
        uint64_t get_epoch(uint64_t index) const;
        uint64_t current_epoch() const;
        uint64_t next_index() const;
        uint64_t starting_index() const;
        uint64_t latest_log_epoch() const;
        uint64_t latest_log_index() const;
        uint64_t latest_committed() const;
    private:
        std::unordered_map<uint64_t, std::vector<Entry>> log_;
        //pairs are [starting index, length];
        std::unordered_map<uint64_t, std::pair<uint64_t, uint64_t>> spans_;

        uint64_t created_epoch_;
        uint64_t starting_index_;
        uint64_t latest_epoch_;
        uint64_t latest_log_epoch_;
        uint64_t latest_log_index_;
        uint64_t latest_committed_;
};

template<entry Entry>
LogState<Entry>::LogState(uint64_t epoch, uint64_t index) 
: created_epoch_(epoch)
, starting_index_(index)
, latest_epoch_(epoch)
, latest_log_epoch_(epoch)
, latest_log_index_(index) 
, latest_committed_(starting_index_){
    log_[epoch] = std::vector<Entry>();
    spans_[epoch] = std::pair(starting_index_+1, 0);
}

template<entry Entry>
LogStatus LogState<Entry>::append_message(Entry entry) {
    if(entry.epoch() < latest_log_epoch_ || entry.index() != latest_log_index_ + 1) return LogStatus::OUT_OF_SEQUENCE;
    log_[entry.epoch()].emplace_back(entry);
    if (spans_[entry.epoch()].second == 0)
        spans_[entry.epoch()].first = entry.index();
    spans_[entry.epoch()].second++;
    latest_log_epoch_ = entry.epoch();
    latest_log_index_++;
    return LogStatus::OK;
}

template<entry Entry>
LogStatus LogState<Entry>::commit_message(uint64_t index) {
    if(index != latest_committed_ + 1) return LogStatus::OUT_OF_SEQUENCE;
    latest_committed_++;
    return LogStatus::OK;
}

template<entry Entry>
std::vector<Entry> LogState<Entry>::get_all_since(uint64_t index) const {
    if(index <= starting_index_ || index > latest_log_index_) return std::vector<Entry>();
    std::vector<Entry> res;
    auto epoch = get_epoch(index);
    if (epoch == UINT64_MAX) return res;
    const auto& [starting, len] = spans_.at(epoch);
    auto offset = index - starting;
    res.insert(res.end(), log_.at(epoch).begin() + offset, log_.at(epoch).end());
    for(std::size_t e = epoch + 1; e <= latest_epoch_; e++) {
        res.insert(res.end(), log_.at(e).begin(), log_.at(e).end());
    } 
    return res;
}

template<entry Entry>
void LogState<Entry>::first_index(uint64_t first_index) {
    if(first_index <= starting_index_) throw std::logic_error("Cannot go back in index.");
    starting_index_ = first_index;
    latest_log_index_ = first_index;
    latest_committed_ = first_index;
}

template<entry Entry>
void LogState<Entry>::new_epoch(uint64_t epoch) {
    if (epoch <= latest_epoch_) throw std::logic_error("Cannot go back in epochs."); // FIX: reversed condition
    for(std::size_t e = latest_epoch_+1; e <= epoch; e++){
        log_[e] = std::vector<Entry>();
        spans_[e] = std::pair(latest_log_index_ + 1, 0);
    }
    latest_epoch_ = epoch;
}

template<entry Entry>
std::optional<Entry> LogState<Entry>::get_index(uint64_t index) const {
    if(index <= starting_index_ || index > latest_log_index_) return std::nullopt;
    auto epoch = get_epoch(index);
    if(epoch == UINT64_MAX) return std::nullopt;
    const auto& [start, len] = spans_.at(epoch);
    const auto& ref = log_.at(epoch).at(index-start);
    return Entry(ref);
}

template<entry Entry>
uint64_t LogState<Entry>::get_epoch(uint64_t index) const {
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

template<entry Entry>
uint64_t LogState<Entry>::current_epoch() const {
    return latest_epoch_;
}

template<entry Entry>
uint64_t LogState<Entry>::next_index() const { 
    return latest_log_index_ + 1;
}

template<entry Entry>
uint64_t LogState<Entry>::starting_index() const {
    return starting_index_;
}

template<entry Entry>
uint64_t LogState<Entry>::latest_log_epoch() const {
    return latest_log_epoch_;
}

template<entry Entry>
uint64_t LogState<Entry>::latest_log_index() const {
    return latest_log_index_;
}

template<entry Entry>
uint64_t LogState<Entry>::latest_committed() const {
    return latest_committed_;
}

} //namespace chat

#endif //UTILS_LOG_STATE_H