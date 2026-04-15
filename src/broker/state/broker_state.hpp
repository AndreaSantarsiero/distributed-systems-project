#ifndef BROKER_STATE_H
#define BROKER_STATE_H

#include "network/network_map.hpp"
#include "protocol/message_handler.hpp"
#include "utils/logger.hpp"

namespace chat::broker {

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
        LogState& log();
        BrokerMap& broker_map();
        void apply_entry(Entry& entry);
        constexpr virtual std::string name() const = 0;
        void log(LogLevel::Level lvl, std::string_view msg) const;
    private:
        Broker& broker_;
        LogState log_state_;
        BrokerMap net_map_;
};

} //namespace chat::broker

#endif