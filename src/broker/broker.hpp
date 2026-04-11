#ifndef BROKER_H
#define BROKER_H

#include "network/network.hpp"
#include "network/network_map.hpp"
#include "protocol/broker_message.hpp"
#include "state/broker_state.hpp"
#include "utils/lockqueue.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/udp.hpp>

#include <memory>

namespace chat::broker {

using BrokerMessage = BrokerMessage;
using BrokerDescriptor = BrokerDescriptor;

class Broker {
    public:
        Broker(std::string local_addr, uint16_t local_port, std::string multi_addr, uint16_t multicast_port);

        void start();
        void stop();

        void transition(std::unique_ptr<BrokerState> new_state);
        void receive(std::unique_ptr<BrokerMessage> msg);
        void handle(const BrokerMessage& msg);

        void send_to(BrokerDescriptor to, const BrokerMessage& msg);
        void send_to_endpoint(const boost::asio::ip::udp::endpoint& ep, const BrokerMessage& msg);
        void send_broadcast(const BrokerMessage& msg);

        void set_uuid(uint64_t uuid);
        uint64_t uuid() const;
        const boost::asio::ip::udp::endpoint& last_sender() const;
        boost::asio::ip::udp::endpoint local_endpoint() const;
        boost::asio::io_context& context();

        Broker(Broker&& other) = delete;
        Broker(const Broker& other) = delete;
        Broker &operator=(const Broker& other) = delete;
        Broker &operator=(Broker&& other) = delete;
        ~Broker();
    private:
        bool running_;
        uint64_t uuid_;
        std::unique_ptr<BrokerState> state_;
        LockQueue<std::unique_ptr<BrokerMessage>> queue_;
        Network net_;
        boost::asio::ip::udp::endpoint last_sender_;
        boost::asio::ip::udp::endpoint my_endpoint_;
};

}

#endif
