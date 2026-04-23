#pragma once

#include "common/protocol/broker_message.hpp"

namespace chat::broker {

class MessageHandler
{
    public:
        virtual void on_sendreq(const SendReqMessage& msg);
        virtual void on_reqack(const RequestAckMessage& msg);
        virtual void on_logappend(const LogAppendMessage& msg);
        virtual void on_logack(const LogAckMessage& msg);
        virtual void on_logcommit(const LogCommitMessage& msg);
        virtual void on_retransmitreq(const RetransmitRequestMessage& msg);
        virtual void on_retransmit(const RetransmitMessage& msg);
        virtual void on_requestvote(const RequestVoteMessage& msg);
        virtual void on_voteack(const VoteAckMessage& msg);
        virtual void on_discovery(const DiscoveryMessage& msg);
        virtual void on_map(const BrokerMapMessage& msg);
        virtual void on_mapack(const MapAckMessage& msg);
        virtual void on_leave(const BrokerLeaveMessage& msg);
        virtual void on_endquiescence(const EndQuiescenceMessage& msg);
        virtual void on_clientconnreq(const ClientConnectionRequestMessage& msg);
        virtual void on_clientkeepalive(const ClientKeepAliveMessage& msg);
        virtual void on_clientsendreq(const ClientSendRequestMessage& msg);
        virtual void on_clientdisconnect(const ClientDisconnectionRequestMessage& msg);
    protected:
        MessageHandler();
};

} //namespace chat::broker