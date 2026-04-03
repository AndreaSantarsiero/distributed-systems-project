#ifndef BROKER_STATE_H
#define BROKER_STATE_H

#include "network/network_map.hpp"
#include "protocol/message_handler.hpp"

using ChatState = chat::ChatState;

namespace chat::broker {

static constexpr std::size_t MIN_BROKERS_FOR_OPERATION = 3;

class Broker;

std::size_t majority(std::size_t how_many);

class BrokerState : public MessageHandler {
    public:
        virtual ~BrokerState() = default;
    protected:
        BrokerState(Broker& broker);
        BrokerState(BrokerState&& other) = default;
        BrokerState &operator=(BrokerState&& other) = delete;
        BrokerState(const BrokerState& other) = delete;
        BrokerState &operator=(const BrokerState& other) = delete;
        Broker& broker();
        const Broker& broker() const;
        ChatState& chat();
        BrokerMap& broker_map();
    private:
        Broker& broker_;
        ChatState chat_state_;
        BrokerMap net_map_;
};

}

#endif