#ifndef BROKER_H
#define BROKER_H

#include "broker/network/network.hpp"
#include "broker/state/broker_state.hpp"
#include "common/protocol/broker_message.hpp"

#include "broker/i_broker.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/asio/io_context_strand.hpp>
#include <boost/asio/strand.hpp>
#include <boost/asio/ip/udp.hpp>
#include <boost/asio/executor_work_guard.hpp>

#include <cstddef>
#include <memory>

namespace chat::broker {

using BrokerMessage = BrokerMessage;
using NetDescriptor = NetDescriptor;

class Broker : public IBroker {
    public:
        Broker(std::string local_addr, uint16_t local_port, std::string multi_addr, uint16_t multicast_port);
        void start();
        void stop();
        std::size_t iter();
        void new_iter();
        //State pattern
        void reset() override;
        void transition(std::shared_ptr<BrokerState> new_state) override;
        //Net
        ba::ip::udp::endpoint endpoint() const override;
        void send_to(NetDescriptor to, const Message& msg) override;
        void send_to_endpoint(const boost::asio::ip::udp::endpoint& ep, const Message& msg) override;
        void send_broadcast(const BrokerMessage& msg) override;
        
        //State management
        std::shared_ptr<BrokerState> get_state_handle() override;
        uint64_t seq() const override;
        void set_uuid(uint64_t uuid) override;
        uint64_t uuid() const override;

        ba::io_context& ctx() override;

        Broker(Broker&& other) = delete;
        Broker(const Broker& other) = delete;
        Broker &operator=(const Broker& other) = delete;
        Broker &operator=(Broker&& other) = delete;
        ~Broker();
    private:
        void apply_event(std::unique_ptr<BrokerMessage> msg);
        bool running_;
        uint64_t uuid_;

        std::size_t current_iter_;

        ba::io_context ctx_;
        std::shared_ptr<BrokerState> state_;
        uint64_t seq_;
        
        Network net_;
};

}

#endif
