#pragma once

namespace chat::broker {

class Message;

class BrokerMessageHandler 
{
    public:
        virtual void handle(const Message& msg) = 0;
    protected:
        BrokerMessageHandler();
};

}