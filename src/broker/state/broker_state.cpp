#include "broker_state.hpp"
#include "broker.hpp"
#include "utils/logger.hpp"

namespace chat::broker {

std::size_t majority(std::size_t how_many) {
    return how_many/2 + 1;
}

BrokerState::BrokerState(Broker& broker) 
: broker_(broker), chat_state_(ChatState(0)), net_map_() {}

Broker& BrokerState::broker() {
    return broker_;
}

const Broker& BrokerState::broker() const {
    return broker_;
}

ChatState& BrokerState::chat() {
    return chat_state_;
}

BrokerMap& BrokerState::broker_map() {
    return net_map_;
}

void BrokerState::log(LogLevel::Level lvl, std::string_view msg) const {
    Logger::get_or().log(lvl, msg, name());
}

}