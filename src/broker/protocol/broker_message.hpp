#pragma once

#include "protocol/message.hpp"
#include "state/chat_state.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace chat::broker::msg {

class BrokerMessageHandler;

using Message = chat::msg::Message;
using ChatMessage = chat::state::ChatMessage;

class BrokerMessage : public virtual Message {
    public:
        virtual void get_handled(BrokerMessageHandler& handler) const = 0;
        virtual std::vector<uint8_t> serialize() const override = 0;
};

class RequestVoteMessage : public BrokerMessage {
    public:
        RequestVoteMessage(std::string voted_uuid, uint64_t term, uint64_t log_epoch, uint64_t log_index);
        void get_handled(BrokerMessageHandler& handler) const override;
        std::string voted_uuid() const;
        uint64_t term() const;
        uint64_t latest_epoch() const;
        uint64_t latest_index() const;
    private:
        std::string voted_uuid_;
        uint64_t term_;
        uint64_t latest_msg_epoch_;
        uint64_t latest_msg_index_;
};

class AppendMessageEntry {
    public:
        AppendMessageEntry(uint64_t index, ChatMessage msg);
        uint64_t index() const;
        ChatMessage msg() const;
    private:
        uint64_t index_;
        ChatMessage msg_;
};

class LogAppendMessage : public BrokerMessage {
    public:
        LogAppendMessage(uint64_t term, std::vector<AppendMessageEntry>&& to_append);
        void get_handled(BrokerMessageHandler& handler) const override;    
        uint64_t term() const;
        const std::vector<AppendMessageEntry>& to_append() const;
    private:
        uint64_t term_;
        std::vector<AppendMessageEntry> to_append_;
};

class LogAckMessage : public BrokerMessage {
    public:
        LogAckMessage(std::string uuid, uint64_t index);
        void get_handled(BrokerMessageHandler& handler) const override;
        std::string uuid() const;
        uint64_t index() const;
    private:
        std::string uuid_;
        uint64_t index_;
};

class LogCommitMessage : public BrokerMessage {
    public:
        LogCommitMessage(uint64_t index);
        void get_handled(BrokerMessageHandler& handler) const override;
        uint64_t index() const;
    private:
        uint64_t index_;
};

class NewChatMessage : public BrokerMessage {
    public:    
        NewChatMessage(std::string uuid, ChatMessage msg);
        void get_handled(BrokerMessageHandler& handler) const override;
        std::string uuid() const;
        ChatMessage msg() const;
    private:
        std::string uuid_;
        ChatMessage msg_;
};


}