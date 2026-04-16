#ifndef BROKER_H
#define BROKER_H

#include "network/network.hpp"
#include "network/network_map.hpp"
#include "protocol/broker_message.hpp"
#include "state/broker_state.hpp"
#include "utils/lockqueue.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/asio/io_context_strand.hpp>
#include <boost/asio/strand.hpp>
#include <boost/asio/ip/udp.hpp>

#include <memory>

namespace chat::broker {

using BrokerMessage = BrokerMessage;
using BrokerDescriptor = BrokerDescriptor;

class Broker {
    public:
        Broker(std::string local_addr, uint16_t local_port, std::string multi_addr, uint16_t multicast_port);
        void start();
        void apply_event();
        void stop();
        //State pattern
        void reset();
        void transition(std::unique_ptr<BrokerState> new_state);
        //Net
        void send_to(BrokerDescriptor to, const BrokerMessage& msg);
        void send_to_endpoint(const boost::asio::ip::udp::endpoint& ep, const BrokerMessage& msg);
        void send_broadcast(const BrokerMessage& msg);
        
        //State management
        void set_uuid(uint64_t uuid);
        uint64_t uuid() const;

        ba::io_context& ctx();

        Broker(Broker&& other) = delete;
        Broker(const Broker& other) = delete;
        Broker &operator=(const Broker& other) = delete;
        Broker &operator=(Broker&& other) = delete;
        ~Broker();
    private:
        bool running_;
        uint64_t uuid_;

        ba::io_context ctx_;
        std::unique_ptr<BrokerState> state_;
        LockQueue<std::unique_ptr<BrokerMessage>> queue_;
        
        Network net_;
};

}

#endif
