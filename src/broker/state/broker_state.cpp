#include "broker_state.hpp"
#include <unordered_map>

#include "broker.hpp"

namespace chat::broker {

BrokerState::BrokerState(Broker& broker) 
: broker_(broker), chat_state_(ChatState(0)), net_map_(BrokerMap(std::unordered_map<std::string, BrokerDescriptor>())) {}

Broker& BrokerState::broker() {
    return broker_;
}

ChatState& BrokerState::chat() {
    return chat_state_;
}

BrokerMap& BrokerState::broker_map() {
    return net_map_;
}

}