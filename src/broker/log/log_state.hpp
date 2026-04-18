#ifndef CHAT_STATE_H
#define CHAT_STATE_H

#include "broker/network/network_map.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace chat::broker {

enum class LogStatus : uint8_t {
    OK,
    OUT_OF_SEQUENCE,
};

using ChatMessage = std::string;

using EntryData = std::variant<ChatMessage, BrokerDescriptor, uint64_t>; 

class Entry {
    public:
        enum class Type : uint8_t {
            MSG, 
            JOIN, 
            LEAVE,
        };

        Entry() {};
        Entry(uint64_t epoch, uint64_t index, EntryData data);
        std::size_t serialized_size() const;
        uint64_t epoch() const;
        uint64_t index() const;
        Type type() const;
        EntryData data() const;
    private:
        uint64_t epoch_;
        uint64_t index_;
        EntryData data_;
};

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
        void new_epoch(uint64_t epoch);
        std::optional<Entry> get_index(uint64_t index) const;
        uint64_t get_epoch(uint64_t index) const;
        uint64_t current_epoch() const;
        uint64_t next_index() const;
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

} //namespace chat::broker

#endif