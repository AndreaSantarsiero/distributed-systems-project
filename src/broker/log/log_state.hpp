#ifndef CHAT_STATE_H
#define CHAT_STATE_H

#include "network/network_map.hpp"
#include <cstdint>
#include <deque>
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

class EpochLog {
    public:
        //New one is blank epoch chat.
        EpochLog();
        //No copy constructor.
        EpochLog(const EpochLog &other) = delete;
        EpochLog &operator=(EpochLog& other) = delete;
        //Only moved.
        EpochLog(EpochLog &&) = default;
        EpochLog &operator=(EpochLog &&) = default;
        //Access.
        LogStatus append(uint64_t index, const EntryData& message);
        std::optional<EntryData> get_index(uint64_t index) const;
        std::vector<EntryData> get_all() const;
        uint64_t latest_index() const;
    private:
        std::deque<EntryData> chat_;
        uint64_t next_;
};

class LogState {
    public:
        //New one is blank state.
        LogState(uint64_t epoch);
        //No copy constructor.
        LogState(const LogState &other) = delete;
        LogState &operator=(LogState& other) = delete;
        //Only moved.
        LogState(LogState &&) = default;
        LogState &operator=(LogState &&) = default;
        //Access.
        LogStatus append_message(Entry entry);
        std::vector<Entry> get_all_since(uint64_t epoch, uint64_t index);
        void new_epoch(uint64_t epoch);
        std::optional<EntryData> get_index(uint64_t epoch, uint64_t index) const;
        uint64_t current_epoch() const;
        uint64_t latest_index(uint64_t epoch) const;
        uint64_t latest_log_epoch() const;
        uint64_t latest_log_index() const;
    private:
        std::unordered_map<uint64_t, EpochLog> epochs_;
        uint64_t created_epoch_;
        uint64_t latest_epoch_;
        uint64_t latest_log_epoch_;
        uint64_t latest_log_index_;
};

}

#endif