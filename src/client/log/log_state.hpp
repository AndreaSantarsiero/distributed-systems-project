#ifndef CLIENT_LOG_STATE_H
#define CLIENT_LOG_STATE_H

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace chat::client {

enum class LogStatus : uint8_t {
    OK,
    OUT_OF_SEQUENCE,
};

using ChatMessage = std::string;

using ClientEntryData = std::optional<ChatMessage>; 

class ClientEntry {
    public:
        enum class Type : uint8_t {
            MSG, 
            IGNORE,
        };

        ClientEntry() {};
        ClientEntry(uint64_t epoch, uint64_t index, ClientEntryData data);
        std::size_t serialized_size() const;
        uint64_t epoch() const;
        uint64_t index() const;
        Type type() const;
        ClientEntryData data() const;
    private:
        uint64_t epoch_;
        uint64_t index_;
        ClientEntryData data_;
};

class ClientLogState {
    public:
        //New one is blank state.
        ClientLogState(uint64_t epoch, uint64_t index);
        //No copy constructor.
        ClientLogState(const ClientLogState &other) = delete;
        ClientLogState &operator=(ClientLogState& other) = delete;
        //Only moved.
        ClientLogState(ClientLogState &&) = default;
        ClientLogState &operator=(ClientLogState &&) = default;
        //Access.
        LogStatus append_message(ClientEntry entry);
        LogStatus commit_message(uint64_t);
        std::vector<ClientEntry> get_all_since(uint64_t index) const;
        void new_epoch(uint64_t epoch);
        std::optional<ClientEntry> get_index(uint64_t index) const;
        uint64_t get_epoch(uint64_t index) const;
        uint64_t current_epoch() const;
        uint64_t next_index() const;
        uint64_t latest_log_epoch() const;
        uint64_t latest_log_index() const;
        uint64_t latest_committed() const;
    private:
        std::unordered_map<uint64_t, std::vector<ClientEntry>> log_;
        //pairs are [starting index, length];
        std::unordered_map<uint64_t, std::pair<uint64_t, uint64_t>> spans_;

        uint64_t created_epoch_;
        uint64_t starting_index_;
        uint64_t latest_epoch_;
        uint64_t latest_log_epoch_;
        uint64_t latest_log_index_;
        uint64_t latest_committed_;
};

} //namespace chat::client

#endif //CLIENT_LOG_STATE_H