#pragma once

#include <boost/asio/io_context.hpp>
#include <memory>

#include "network/network.hpp"
#include "network/network_map.hpp"
#include "protocol/broker_message.hpp"

namespace chat::broker {

namespace state {
    class BrokerState;
}

using BrokerMessage = msg::BrokerMessage;
using BrokerDescriptor = net::broker::BrokerDescriptor;

class Broker {
    public:
        Broker(std::string uuid, net::Config config);
        void transition(std::unique_ptr<state::BrokerState> new_state);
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
        std::unique_ptr<state::BrokerState> state_;
        boost::asio::io_context context_;
        net::Network net_;
};

}
