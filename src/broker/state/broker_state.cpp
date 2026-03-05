#include "broker_state.hpp"
#include <unordered_map>

namespace chat::broker::state {

BrokerState::BrokerState() 
: chat_state_(ChatState(0)), net_map_(BrokerMap(std::unordered_map<std::string, BrokerDescriptor>())) {}

ChatState& BrokerState::chat() {
    return chat_state_;
}

BrokerMap& BrokerState::broker_map() {
    return net_map_;
}

}