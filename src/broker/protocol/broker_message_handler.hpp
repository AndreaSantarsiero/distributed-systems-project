#pragma once

#include "protocol/broker_message.hpp"

namespace chat::broker::msg {

class BrokerMessageHandler
{
    public:
        virtual void on_requestvote(const RequestVoteMessage& msg);
        virtual void on_logappend(const LogAppendMessage& msg);
        virtual void on_logack(const LogAckMessage& msg);
        virtual void on_logcommit(const LogCommitMessage& msg);
        virtual void on_newmessage(const NewChatMessage& msg);
    protected:
        BrokerMessageHandler();
};

}