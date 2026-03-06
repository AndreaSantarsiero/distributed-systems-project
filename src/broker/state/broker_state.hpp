#pragma once

#include "broker.hpp"
#include "state/chat_state.hpp"
#include "network/network_map.hpp"
#include "protocol/broker_message_handler.hpp"

using Broker = chat::broker::Broker;
using ChatState = chat::state::ChatState;
using BrokerMap = net::broker::BrokerMap;
using BrokerDescriptor = net::broker::BrokerDescriptor;

namespace chat::broker::state {

class BrokerState : public msg::BrokerMessageHandler {
    protected:
        BrokerState(Broker& broker);
        BrokerState(BrokerState&& other) = default;
        BrokerState &operator=(BrokerState&& other) = delete;
        BrokerState(const BrokerState& other) = delete;
        BrokerState &operator=(const BrokerState& other) = delete;
        Broker& broker();
        ChatState& chat();
        BrokerMap& broker_map();
        virtual ~BrokerState() = default; 
    private:
        Broker& broker_;
        ChatState chat_state_;
        BrokerMap net_map_;
};

}