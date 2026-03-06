#pragma once

#include "network/network_map.hpp"
#include "protocol/broker_message_handler.hpp"
#include "state/chat_state.hpp"

using ChatState = chat::state::ChatState;
using BrokerMap = net::broker::BrokerMap;
using BrokerDescriptor = net::broker::BrokerDescriptor;

namespace chat::broker::state {

class BrokerState : public msg::BrokerMessageHandler {
    public:
        BrokerState(const BrokerState& other) = delete;
        BrokerState &operator=(const BrokerState& other) = delete;
    protected:
        BrokerState();
        BrokerState(BrokerState&& other) = default;
        BrokerState &operator=(BrokerState&& other) = default;
        ChatState& chat();
        BrokerMap& broker_map();
    private:
        ChatState chat_state_;
        BrokerMap net_map_;
};

}