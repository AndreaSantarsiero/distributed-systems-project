#include "broker/state/broker_state.hpp"
#include "common/utils/logger.hpp"

namespace chat::broker {

std::size_t majority(std::size_t how_many) {
    return how_many/2 + 1;
}

BrokerState::BrokerState(IBroker& broker) 
: broker_(broker), log_state_(LogState(0, 0)), net_map_() {}

IBroker& BrokerState::broker() {
    return broker_;
}

const IBroker& BrokerState::broker() const {
    return broker_;
}

LogState& BrokerState::log() {
    return log_state_;
}

BrokerMap& BrokerState::broker_map() {
    return net_map_;
}

void BrokerState::apply_entry(const Entry& entry) {
    switch(entry.type()){
        case Entry::Type::MSG: {
            auto str = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(entry.data());
            log(LogLevel::INFO, "Message: "+str);
            break;
        }
        case Entry::Type::JOIN: {
            auto bd = std::get<static_cast<uint8_t>(Entry::Type::JOIN)>(entry.data());
            log(LogLevel::INFO, "UUID: "+std::to_string(bd.uuid())+"Joined with addr/port: "+bd.address()+"/"+std::to_string(bd.port()));
            broker_map().add(bd.uuid(), bd);
            break;
        }
        case Entry::Type::LEAVE: {
            auto uuid = std::get<static_cast<uint8_t>(Entry::Type::LEAVE)>(entry.data());
            log(LogLevel::INFO, "UUID: "+std::to_string(uuid)+" Left");
            broker_map().remove(uuid);
            break;
        }
    }
}

void BrokerState::log(LogLevel::Level lvl, std::string_view msg) const {
    Logger::get_or().log(lvl, msg, name());
}

}