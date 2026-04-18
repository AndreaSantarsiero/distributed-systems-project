#ifndef CLIENT_MESSAGE_HANDLER_H
#define CLIENT_MESSAGE_HANDLER_H

#include "client/protocol/client_message.hpp"

namespace chat::client {

class MessageHandler
{
    public:
        virtual void on_connectionack(const ConnectionAckMessage& msg);
        virtual void on_sendreqack(const SendRequestAckMessage& msg);
        virtual void on_commsince(const CommittedSinceMessage& msg);
    protected:
        MessageHandler();
};

} //namespace chat::client

#endif //CLIENT_MESSAGE_HANDLER_H