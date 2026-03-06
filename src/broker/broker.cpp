#include "broker.hpp"

#include "network/network_map.hpp"
#include "state/broker_state.hpp"
#include "state/init_state.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/system/detail/error_code.hpp>
#include <iostream>
#include <memory>

namespace chat::broker {

Broker::Broker(std::string uuid, net::Config config)
: uuid_(uuid), state_(std::make_unique<state::InitBrokerState>(*this)), net_(context_, config) {}

void Broker::transition(std::unique_ptr<state::BrokerState> new_state) {
    state_ = std::move(new_state);
}

void Broker::receive(const BrokerMessage& msg) {
    msg.get_handled(*state_);
}

void Broker::send_to(net::broker::BrokerDescriptor to, const BrokerMessage& msg) {
    (void) to;
    (void) msg;
    /*TODO*/
}

void Broker::send_broadcast(const BrokerMessage& msg) {
    auto serialized = msg.serialize();
    net_.broadcast(serialized, [](boost::system::error_code ec){
        if(ec){
            std::cerr << "Send broadcast failed with message: " << ec.message() << "\n";
        }
    });
}

boost::asio::io_context& Broker::context() {
    return context_;
}

}