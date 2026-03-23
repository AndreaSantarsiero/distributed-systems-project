#ifndef CHAT_STATE_H
#define CHAT_STATE_H

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace chat {

enum class ChatStatus : uint8_t {
    OK,
    OUT_OF_SEQUENCE,
};

using ChatMessage = std::string;

class Entry {
    public:
        Entry() {};
        Entry(uint64_t epoch, uint64_t index, ChatMessage msg);
        std::size_t serialized_size() const;
        uint64_t epoch() const;
        uint64_t index() const;
        ChatMessage msg() const;
    private:
        uint64_t epoch_;
        uint64_t index_;
        ChatMessage msg_;
};

class EpochChat {
    public:
        //New one is blank epoch chat.
        EpochChat();
        //No copy constructor.
        EpochChat(const EpochChat &other) = delete;
        EpochChat &operator=(EpochChat& other) = delete;
        //Only moved.
        EpochChat(EpochChat &&) = default;
        EpochChat &operator=(EpochChat &&) = default;
        //Access.
        ChatStatus append(uint64_t index, const ChatMessage& message);
        std::optional<ChatMessage> get_index(uint64_t index) const;
        std::vector<ChatMessage> get_all() const;
        uint64_t latest_index() const;
    private:
        std::deque<ChatMessage> chat_;
        uint64_t next_;
};

class ChatState {
    public:
        //New one is blank state.
        ChatState(uint64_t epoch);
        //No copy constructor.
        ChatState(const ChatState &other) = delete;
        ChatState &operator=(ChatState& other) = delete;
        //Only moved.
        ChatState(ChatState &&) = default;
        ChatState &operator=(ChatState &&) = default;
        //Access.
        ChatStatus append_message(uint64_t epoch, uint64_t index, const ChatMessage& message);
        std::vector<Entry> get_all_since(uint64_t epoch, uint64_t index);
        void new_epoch(uint64_t epoch);
        std::optional<ChatMessage> get_index(uint64_t epoch, uint64_t index) const;
        uint64_t current_epoch() const;
        uint64_t latest_index(uint64_t epoch) const;
    private:
        std::unordered_map<uint64_t, EpochChat> epochs_;
        uint64_t created_epoch_;
        uint64_t latest_epoch_;
};

}

#endif