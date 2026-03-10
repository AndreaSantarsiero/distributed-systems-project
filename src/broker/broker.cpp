#include "broker.hpp"

#include "state/init_state.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/system/detail/error_code.hpp>
#include <memory>

namespace chat::broker {

Broker::Broker(std::string uuid, Config config)
: uuid_(uuid), state_(std::make_unique<InitBrokerState>(*this))/*, net_(context_, config) */{}

void Broker::transition(std::unique_ptr<BrokerState> new_state) {
    state_ = std::move(new_state);
}

void Broker::receive(const BrokerMessage& msg) {
    (void) msg;
    /*TODO*/
}

void Broker::send_to(BrokerDescriptor to, const BrokerMessage& msg) {
    (void) to;
    (void) msg;
    /*TODO*/
}

void Broker::send_broadcast(const BrokerMessage& msg) {
    (void) msg;
    /*TODO*/
}

boost::asio::io_context& Broker::context() {
    return context_;
}

}