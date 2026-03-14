#include "broker.hpp"
#include "state/init_state.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/system/detail/error_code.hpp>
#include <iostream>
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
    auto tx_buf = net_.request_tx_buffer();
    tx_buf->resize(MAX_UDP_PACKET_SIZE);
    auto msg_size = msg.serialize(tx_buf);
    auto span = std::span<uint8_t>(tx_buf->data(), msg_size);
    net_.send_pt2pt(
        span, to.address(), to.port(), 
        [msg_size, tx_buf = std::move(tx_buf)](boost::system::error_code ec, std::size_t size) mutable {
            if(ec) { 
                std::cerr << "Send p2p failed with ec: " << ec.message() << "\n";
            }
            if(size != msg_size) {
                std::cerr << "Failed to send p2p message fully, only sent: " << size << " out of " << msg_size << "\n";
            }
            tx_buf->clear();
    });
}

void Broker::send_broadcast(const BrokerMessage& msg) {
    auto tx_buf = net_.request_tx_buffer();
    tx_buf->resize(MAX_UDP_PACKET_SIZE);
    auto msg_size = msg.serialize(tx_buf);
    auto span = std::span<uint8_t>(tx_buf->data(), msg_size);
    net_.send_broad(
        span, 
        [msg_size, tx_buf = std::move(tx_buf)](boost::system::error_code ec, std::size_t size) mutable {
        if(ec) { 
            std::cerr << "Send p2p failed with ec: " << ec.message() << "\n";
        }
        if(size != msg_size) {
            std::cerr << "Failed to send p2p message fully, only sent: " << size << " out of " << msg_size << "\n";
        }
        tx_buf->clear();
    });
}

boost::asio::io_context& Broker::context() {
    return net_.context();
}

}