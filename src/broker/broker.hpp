#ifndef BROKER_H
#define BROKER_H

#include <memory>
#include <boost/asio/io_context.hpp>

#include "network/network_map.hpp"
#include "protocol/broker_message.hpp"
#include "state/broker_state.hpp"

namespace chat::broker {

class Config{};
class Network{};

using BrokerMessage = BrokerMessage;
using BrokerDescriptor = BrokerDescriptor;

class Broker {
    public:
        Broker(std::string uuid, Config config);
        void transition(std::unique_ptr<BrokerState> new_state);
        void receive(const BrokerMessage& msg);
        void send_to(BrokerDescriptor to, const BrokerMessage& msg);
        void send_broadcast(const BrokerMessage& msg);
        boost::asio::io_context& context();
        Broker(Broker&& other) = delete;
        Broker(const Broker& other) = delete;
        Broker &operator=(const Broker& other) = delete;
        Broker &operator=(Broker&& other) = delete;
        ~Broker();
    private:
        std::string uuid_;
        std::unique_ptr<BrokerState> state_;
        boost::asio::io_context context_;
        Network net_;
};

}

#endif
