#pragma once

#include "protocol/broker_message.hpp"

namespace chat::broker {

class MessageHandler
{
    public:
        virtual void on_newmessage(const NewChatMessage& msg);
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
        virtual void on_join(const BrokerJoinMessage& msg);
        virtual void on_leave(const BrokerLeaveMessage& msg);
        virtual void on_endquiescence(const EndQuiescenceMessage& msg);

    protected:
        MessageHandler();
};

} //namespace chat::broker