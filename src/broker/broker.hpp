#ifndef BROKER_H
#define BROKER_H

#include "broker/network/network.hpp"
#include "broker/network/network_map.hpp"
#include "broker/protocol/broker_message.hpp"
#include "broker/state/broker_state.hpp"
#include "common/utils/lockqueue.hpp"

#include "broker/i_broker.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/asio/io_context_strand.hpp>
#include <boost/asio/strand.hpp>
#include <boost/asio/ip/udp.hpp>
#include <boost/asio/executor_work_guard.hpp>

#include <memory>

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
        void apply_event();
        bool running_;
        uint64_t uuid_;

        ba::io_context ctx_;
        std::unique_ptr<BrokerState> state_;
        LockQueue<std::unique_ptr<BrokerMessage>> queue_;
        
        Network net_;
};

}

#endif
