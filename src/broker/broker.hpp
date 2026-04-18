#ifndef BROKER_H
#define BROKER_H

#include "network/network.hpp"
#include "network/network_map.hpp"
#include "protocol/broker_message.hpp"
#include "state/broker_state.hpp"
#include "utils/lockqueue.hpp"

#include "i_broker.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/asio/io_context_strand.hpp>
#include <boost/asio/strand.hpp>
#include <boost/asio/ip/udp.hpp>
#include <boost/asio/executor_work_guard.hpp>

#include <memory>
#include <thread>

namespace chat::broker {

using BrokerMessage = BrokerMessage;
using BrokerDescriptor = BrokerDescriptor;

class Broker : public IBroker {
    public:
        Broker(std::string local_addr, uint16_t local_port, std::string multi_addr, uint16_t multicast_port);
        void start();
        void stop();
        //State pattern
        void reset() override;
        void transition(std::unique_ptr<BrokerState> new_state) override;
        //Net
        ba::ip::udp::endpoint endpoint() const override;
        void send_to(BrokerDescriptor to, const BrokerMessage& msg) override;
        void send_to_endpoint(const boost::asio::ip::udp::endpoint& ep, const BrokerMessage& msg) override;
        void send_broadcast(const BrokerMessage& msg) override;
        
        //State management
        void set_uuid(uint64_t uuid) override;
        uint64_t uuid() const override;

        ba::io_context& ctx() override;

        Broker(Broker&& other) = delete;
        Broker(const Broker& other) = delete;
        Broker &operator=(const Broker& other) = delete;
        Broker &operator=(Broker&& other) = delete;
        ~Broker();
    private:
        bool running_;
        uint64_t uuid_;

        ba::io_context ctx_;
        ba::executor_work_guard<ba::io_context::executor_type> work_guard_;
        std::unique_ptr<BrokerState> state_;
        LockQueue<std::unique_ptr<BrokerMessage>> queue_;
        
        Network net_;
        std::thread consumer_thread_;
};

}

#endif
