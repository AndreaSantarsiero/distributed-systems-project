#ifndef BROKER_MESSAGE_H
#define BROKER_MESSAGE_H

#include "common/protocol/message.hpp"
#include "common/log/entry.hpp"

#include <cstdint>
#include <vector>
#include <boost/asio/ip/udp.hpp>

namespace chat::broker {

class MessageHandler;

enum class message_type : uint8_t {
    SEND_REQ = 100,
    REQ_ACK,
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
    BROKER_LEAVE,
    END_QUIESCENCE,
    CLIENT_CONN_REQ,
    CLIENT_KEEP_ALIVE,
    CLIENT_SEND_REQ,
    CLIENT_DISC_REQ
};

class BrokerMessage : public Message {
    protected:
        boost::asio::ip::udp::endpoint sender_ep_;
    public:
        virtual void get_handled(MessageHandler& handler) const = 0;
        virtual std::size_t serialize(std::vector<uint8_t>& buf) const = 0;
        virtual ~BrokerMessage() = 0;

        void set_sender(const boost::asio::ip::udp::endpoint& ep) { sender_ep_ = ep; }
        boost::asio::ip::udp::endpoint sender() const { return sender_ep_; }
};

class SendReqMessage : public BrokerMessage {
    public:    
        SendReqMessage(uint64_t uuid, uint64_t req_id, uint64_t last_acked, ChatMessage msg);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t uuid() const;
        uint64_t req_id() const;
        uint64_t last_acked() const;
        ChatMessage msg() const;
        ~SendReqMessage() override;
    private:
        uint64_t uuid_;
        uint64_t req_id_;
        uint64_t last_acked_;
        ChatMessage msg_;
};

class RequestAckMessage : public BrokerMessage {
    public:
        RequestAckMessage(uint64_t epoch, uint64_t req_id, uint64_t assigned_index);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t epoch() const;
        uint64_t req_id() const;
        uint64_t assigned() const;
        ~RequestAckMessage() override;
    private:
        uint64_t epoch_;
        uint64_t req_id_;
        uint64_t assigned_;
};

class LogAppendMessage : public BrokerMessage {
    public:
        LogAppendMessage(uint64_t leader_uuid, uint64_t current_epoch, std::vector<Entry>&& to_append);
        void get_handled(MessageHandler& handler) const override;    
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t leader_uuid() const;
        uint64_t current_epoch() const;
        const std::vector<Entry>& to_append() const;
        ~LogAppendMessage() override;
    private:
        uint64_t leader_uuid_;
        uint64_t current_epoch_;
        std::vector<Entry> to_append_;
};

class LogAckMessage : public BrokerMessage {
    public:
        LogAckMessage(uint64_t uuid, uint64_t last_acked, uint64_t epoch, uint64_t index);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t uuid() const;
        uint64_t last_acked() const;
        uint64_t epoch() const;
        uint64_t index() const;
        ~LogAckMessage() override;
    private:
        uint64_t uuid_;
        uint64_t last_acked_;
        uint64_t epoch_;
        uint64_t index_;
};

class LogCommitMessage : public BrokerMessage {
    public:
        LogCommitMessage(uint64_t leader_uuid, uint64_t epoch, uint64_t index);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t leader_uuid() const;
        uint64_t epoch() const;
        uint64_t index() const;
        ~LogCommitMessage() override;
    private:
        uint64_t leader_uuid_;
        uint64_t epoch_;
        uint64_t index_;
};

class RetransmitRequestMessage : public BrokerMessage {
    public:
        RetransmitRequestMessage(uint64_t uuid, uint64_t epoch, uint64_t index);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t uuid() const;
        uint64_t epoch() const;
        uint64_t index() const;
        ~RetransmitRequestMessage() override;
    private:
        uint64_t uuid_;
        uint64_t epoch_;
        uint64_t index_;
};

class RetransmitMessage : public BrokerMessage {
    public:
        RetransmitMessage(uint64_t leader_uuid, std::vector<Entry>&& retransmitted);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t leader_uuid() const;
        const std::vector<Entry>& retransmitted() const;
        ~RetransmitMessage() override;
    private:
        uint64_t leader_uuid_;
        std::vector<Entry> retransmitted_;
};

class RequestVoteMessage : public BrokerMessage {
    public:
        RequestVoteMessage(uint64_t uuid, uint64_t term, uint64_t log_epoch, uint64_t log_index);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t uuid() const;
        uint64_t term() const;
        uint64_t log_epoch() const;
        uint64_t log_index() const;
        ~RequestVoteMessage() override;
    private:
        uint64_t uuid_;
        uint64_t term_;
        uint64_t log_epoch_;
        uint64_t log_index_;
};

class VoteAckMessage : public BrokerMessage {
    public:
        VoteAckMessage(uint64_t uuid, uint64_t term);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t uuid() const;
        uint64_t term() const;
        ~VoteAckMessage() override;
    private:
        uint64_t uuid_;
        uint64_t term_;
};

class DiscoveryMessage : public BrokerMessage {
    public:
        DiscoveryMessage() = default;
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        ~DiscoveryMessage() override;
};

class BrokerMapMessage : public BrokerMessage {
    public:
        BrokerMapMessage(uint64_t assigned, uint64_t leader, uint64_t epoch_, std::vector<NetDescriptor>&& map);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t assigned() const;
        uint64_t leader() const;
        uint64_t epoch() const;
        const std::vector<NetDescriptor>& map() const;
        ~BrokerMapMessage() override;
    private:
        uint64_t assigned_;
        uint64_t leader_;
        uint64_t epoch_;
        std::vector<NetDescriptor> map_;
};

class MapAckMessage : public BrokerMessage {
    public:
        MapAckMessage(uint64_t uuid);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t uuid() const;
        ~MapAckMessage() override;
    private:
        uint64_t uuid_;
};

class BrokerLeaveMessage : public BrokerMessage {
    public:
        BrokerLeaveMessage(uint64_t uuid);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t uuid() const;
        ~BrokerLeaveMessage() override;
    private:
        uint64_t uuid_;
};

class EndQuiescenceMessage : public BrokerMessage {
    public:
        EndQuiescenceMessage(uint64_t epoch);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t epoch() const;
        ~EndQuiescenceMessage() override;
    private:
        uint64_t epoch_;
};

class ClientConnectionRequestMessage : public BrokerMessage {
    public:
        ClientConnectionRequestMessage();
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        ~ClientConnectionRequestMessage() override;
};

class ClientKeepAliveMessage : public BrokerMessage {
    public:   
        ClientKeepAliveMessage(uint64_t uuid, uint64_t oldest_req, uint64_t index);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t client_uuid() const;
        uint64_t oldest_req() const;
        uint64_t latest_index() const;
        ~ClientKeepAliveMessage() override;
    private:
        uint64_t client_uuid_;
        uint64_t oldest_req_;
        uint64_t latest_index_;
};

class ClientSendRequestMessage : public BrokerMessage {
    public:   
        ClientSendRequestMessage(uint64_t uuid, uint64_t req_id, ChatMessage msg);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t client_uuid() const;
        uint64_t req_id() const;
        ChatMessage msg() const; 
        ~ClientSendRequestMessage() override;
    private:
        uint64_t client_uuid_;
        uint64_t req_id_;
        ChatMessage msg_;
};

class ClientDisconnectionRequestMessage : public BrokerMessage {
    public:   
        ClientDisconnectionRequestMessage(uint64_t uuid);
        void get_handled(MessageHandler& handler) const override;
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        uint64_t client_uuid() const;
        ~ClientDisconnectionRequestMessage() override;
    private:
        uint64_t client_uuid_;
};
} //namespace chat::broker

#endif