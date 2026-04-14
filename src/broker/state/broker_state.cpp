#include "broker_state.hpp"
#include "broker.hpp"
#include "utils/logger.hpp"

namespace chat::broker {

std::size_t majority(std::size_t how_many) {
    return how_many/2 + 1;
}

BrokerState::BrokerState(Broker& broker) 
: broker_(broker), log_state_(LogState(0)), net_map_() {}

Broker& BrokerState::broker() {
    return broker_;
}

const Broker& BrokerState::broker() const {
    return broker_;
}

LogState& BrokerState::log() {
    return log_state_;
}

BrokerMap& BrokerState::broker_map() {
    return net_map_;
}

void BrokerState::log(LogLevel::Level lvl, std::string_view msg) const {
    Logger::get_or().log(lvl, msg, name());
}

}