#ifndef BROKER_MESSAGE_H
#define BROKER_MESSAGE_H

#include "network/network_map.hpp"
#include "protocol/message.hpp"
#include "state/chat_state.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace chat::broker {

class MessageHandler;

enum class message_type : uint8_t {
    NEW_CHAT = 100,
    LOG_APPEND,
    LOG_ACK,
    LOG_COMMIT,
    RETRANSMIT_REQ,
    RETRANSMIT_MSG,
    REQUEST_VOTE,
    VOTE_ACK,
    DISCOVERY,
    MAP_SEND,
    MAP_ACK,
    BROKER_JOIN,
    BROKER_LEAVE,
    END_QUIESCENCE
};

class Entry {
    public:
        Entry(uint64_t epoch, uint64_t index, ChatMessage msg);
        uint64_t epoch() const;
        uint64_t index() const;
        ChatMessage msg() const;
    private:
        uint64_t epoch_;
        uint64_t index_;
        ChatMessage msg_;
};

class BrokerMessage : public virtual Message {
    public:
        virtual void get_handled(MessageHandler& handler) const = 0;
        virtual std::vector<uint8_t> serialize() const override = 0;
};

class NewChatMessage : public BrokerMessage {
    public:    
        NewChatMessage(std::string uuid, ChatMessage msg);
        void get_handled(MessageHandler& handler) const override;
        std::string uuid() const;
        ChatMessage msg() const;
    private:
        std::string uuid_;
        ChatMessage msg_;
};

class LogAppendMessage : public BrokerMessage {
    public:
        LogAppendMessage(uint64_t term, std::vector<Entry>&& to_append);
        void get_handled(MessageHandler& handler) const override;    
        uint64_t epoch() const;
        const std::vector<Entry>& to_append() const;
    private:
        uint64_t epoch_;
        std::vector<Entry> to_append_;
};

class LogAckMessage : public BrokerMessage {
    public:
        LogAckMessage(std::string uuid, uint64_t epoch, uint64_t index);
        void get_handled(MessageHandler& handler) const override;
        std::string uuid() const;
        uint64_t epoch() const;
        uint64_t index() const;
    private:
        std::string uuid_;
        uint64_t epoch_;
        uint64_t index_;
};

class LogCommitMessage : public BrokerMessage {
    public:
        LogCommitMessage(uint64_t epoch, uint64_t index);
        void get_handled(MessageHandler& handler) const override;
        uint64_t epoch() const;
        uint64_t index() const;
    private:
        uint64_t epoch_;
        uint64_t index_;
};

class RetransmitRequestMessage : public BrokerMessage {
    public:
        RetransmitRequestMessage(std::string uuid, uint64_t epoch, uint64_t index);
        void get_handled(MessageHandler& handler) const override;
        std::string uuid() const;
        uint64_t epoch() const;
        uint64_t index() const;
    private:
        std::string uuid_;
        uint64_t epoch_;
        uint64_t index_;
};

class RetransmitMessage : public BrokerMessage {
    public:
        RetransmitMessage(uint64_t epoch, uint64_t index, ChatMessage message);
        void get_handled(MessageHandler& handler) const override;
        uint64_t epoch() const;
        uint64_t index() const;
        ChatMessage msg() const;
    private:
        uint64_t epoch_;
        std::vector<Entry> retransmitted_;
};

class RequestVoteMessage : public BrokerMessage {
    public:
        RequestVoteMessage(std::string voted_uuid, uint64_t term, uint64_t log_epoch, uint64_t log_index);
        void get_handled(MessageHandler& handler) const override;
        std::string voted_uuid() const;
        uint64_t epoch() const;
        uint64_t log_epoch() const;
        uint64_t log_index() const;
    private:
        std::string voted_uuid_;
        uint64_t term_;
        uint64_t log_epoch_;
        uint64_t log_index_;
};

class VoteAckMessage : public BrokerMessage {
    public:
        VoteAckMessage(std::string uuid, uint64_t term);
        void get_handled(MessageHandler& handler) const override;
        std::string uuid() const;
        uint64_t term() const;
    private:
        std::string uuid_;
        uint64_t term_;
};

class DiscoveryMessage : public BrokerMessage {
    public:
        DiscoveryMessage();
        void get_handled(MessageHandler& handler) const override;
};

class BrokerMapMessage : public BrokerMessage {
    public:
        BrokerMapMessage(std::vector<BrokerDescriptor> map);
        void get_handled(MessageHandler& handler) const override;
        std::string assigned() const;
        std::string leader() const;
        std::vector<BrokerDescriptor> map() const;
    private:
        std::string assigned_;
        std::string leader_;
        std::vector<BrokerDescriptor> map_;
};

class MapAckMessage : public BrokerMessage {
    public:
        MapAckMessage(std::string uuid);
        void get_handled(MessageHandler& handler) const override;
        std::string uuid() const;
    private:
        std::string uuid_;
};

class BrokerJoinMessage : public BrokerMessage {
    public:
        BrokerJoinMessage(std::string uuid, std::string addr, uint16_t port);
        void get_handled(MessageHandler& handler) const override;
        std::string uuid() const;
        std::string addr() const;
        uint16_t port() const;
    private:
        std::string uuid_;
        std::string addr_;
        uint16_t port_;
};

class BrokerLeaveMessage : public BrokerMessage {
    public:
        BrokerLeaveMessage(std::string uuid);
        void get_handled(MessageHandler& handler) const override;
        std::string uuid() const;
    private:
        std::string uuid_;
};

class EndQuiescenceMessage : public BrokerMessage {
    public:
        EndQuiescenceMessage(uint64_t epoch);
        void get_handled(MessageHandler& handler) const override;
        uint64_t epoch() const;
    private:
        uint64_t epoch_;
};

}

#endif