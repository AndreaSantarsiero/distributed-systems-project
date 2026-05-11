#ifndef CLIENT_MESSAGE_H
#define CLIENT_MESSAGE_H

#include "common/log/client_entry.hpp"
#include "common/protocol/message.hpp"

#include <vector>

namespace chat::client {

class MessageHandler;

enum class message_type : uint8_t {
    CONN_ACK,
    SEND_REQ_ACK,
    COMMITTED_SINCE
};

class ClientMessage : public Message {
    public:
        virtual std::size_t serialize(std::vector<uint8_t>& buf) const override = 0;
        virtual void get_handled(MessageHandler& handler) const = 0;
        virtual ~ClientMessage() = 0;
};

class ConnectionAckMessage : public ClientMessage {
    public:
        ConnectionAckMessage(uint64_t broker, uint64_t assigned, uint64_t committed);
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        void get_handled(MessageHandler& handler) const override;
        uint64_t broker() const;
        uint64_t assigned_uuid() const;
        uint64_t committed_index() const;
        ~ConnectionAckMessage() override;
    private:
        uint64_t broker_uuid_;
        uint64_t assigned_uuid_;
        uint64_t committed_index_;
};

class SendRequestAckMessage : public ClientMessage {
    public:
        SendRequestAckMessage(uint64_t req_id, bool result);
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        void get_handled(MessageHandler& handler) const override;
        uint64_t req_id() const;
        bool result() const;
        ~SendRequestAckMessage() override;
    private:
        uint64_t req_id_;
        bool result_;
};

class CommittedSinceMessage : public ClientMessage {
    public:
        CommittedSinceMessage(uint64_t latest_index, uint64_t latest_acked_req, std::vector<ClientEntry>&& uncommitted);
        std::size_t serialize(std::vector<uint8_t>& buf) const override;
        void get_handled(MessageHandler& handler) const override;
        uint64_t latest_acked() const;
        uint64_t latest_index() const;
        const std::vector<ClientEntry>& uncommitted() const;
        ~CommittedSinceMessage() override;
    private:
        uint64_t latest_index_;
        uint64_t latest_acked_req_;
        std::vector<ClientEntry> uncommitted_;
};

} //namespace chat::client

#endif //CLIENT_MESSAGE_H