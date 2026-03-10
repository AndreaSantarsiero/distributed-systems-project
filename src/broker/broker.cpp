#include "broker.hpp"
#include "state/init_state.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/system/detail/error_code.hpp>
#include <memory>

namespace chat::broker {

Broker::Broker(std::string uuid, std::string local_addr, uint16_t local_port, std::string multi_addr, uint16_t multicast_port)
: uuid_(uuid), state_(std::make_unique<InitBrokerState>(*this)), net_() {
    net_.bind(local_addr, local_port, multi_addr, multicast_port);
    //FIXME add rest of net binding procedure and start up, needs queue and other systems.
}

void Broker::transition(std::unique_ptr<BrokerState> new_state) {
    state_ = std::move(new_state);
}

void Broker::receive(const BrokerMessage& msg) {
    msg.get_handled(*state_);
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
    return net_.context();
}

}