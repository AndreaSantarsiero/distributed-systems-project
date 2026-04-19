#ifndef BROKER_STATE_H
#define BROKER_STATE_H

#include "broker/network/network_map.hpp"
#include "broker/protocol/message_handler.hpp"
#include "common/utils/logger.hpp"

namespace chat::broker {

class IBroker;

std::size_t majority(std::size_t how_many);

class BrokerState : public MessageHandler {
    public:
        virtual ~BrokerState() = default;
    protected:
        BrokerState(IBroker& broker);
        BrokerState(BrokerState&& other) = default;
        BrokerState &operator=(BrokerState&& other) = delete;
        BrokerState(const BrokerState& other) = delete;
        BrokerState &operator=(const BrokerState& other) = delete;
        IBroker& broker();
        const IBroker& broker() const;
        LogState& log();
        BrokerMap& broker_map();
        BrokerMap& client_map();
        void apply_entry(const Entry& entry);
        constexpr virtual std::string name() const = 0;
        void log(LogLevel::Level lvl, std::string_view msg) const;
    private:
        IBroker& broker_;
        LogState log_state_;
        BrokerMap net_map_;
        BrokerMap client_map_;
};

} //namespace chat::broker

#endif