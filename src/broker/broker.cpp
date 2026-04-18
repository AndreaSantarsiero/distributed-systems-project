#include "broker.hpp"
#include "protocol/broker_deserializer.hpp"
#include "protocol/broker_deserializer.hpp"
#include "state/init_state.hpp"
#include "utils/logger.hpp"

#include <boost/asio/associated_allocator.hpp>
#include <memory>
#include <span>

#include <boost/asio/dispatch.hpp>
#include <boost/asio/strand.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/udp.hpp>


namespace chat::broker {

Broker::Broker(std::string local_addr, uint16_t local_port, std::string multi_addr, uint16_t multicast_port)
: running_(false), 
uuid_(UINT64_MAX),
ctx_(1),
work_guard_(ba::make_work_guard(ctx_)),
state_(nullptr), 
net_() {
    net_.bind(local_addr, local_port, multi_addr, multicast_port);
    state_ = std::make_unique<InitBrokerState>(*this);
    Logger::get_or().log(LogLevel::INFO, "Broker initialized.", "CORE");
}

void Broker::start() {
    Logger::get_or().log(LogLevel::INFO, "Broker starting to listen...", "CORE");
    net_.start_reading([this](NetworkBufferFactory::Value buf, boost::asio::ip::udp::endpoint sender) {
        Logger::get_or().log(LogLevel::DEBUG, "Received raw packet from remote " + sender.address().to_string() + ":" + std::to_string(sender.port()), "NETWORK");
        MessageDeserializer des(std::span<uint8_t>(buf->data(), buf->size()));
        while(des.valid()) {
            auto msg = des.get_message();
            if(msg) {
                msg->set_sender(sender);
                queue_.push_back(std::move(msg));
            }
        }
    });
    running_ = true;
    Logger::get_or().log(LogLevel::INFO, "Broker entering main message loop.", "CORE");

    apply_event();
    ctx_.run();
}


void Broker::apply_event() {
    //FIXME make this async and not busy-waiting.
    boost::asio::dispatch(ctx_, [this](){
        if(!running_) {
            Logger::get_or().log(LogLevel::INFO, "Stopping event loop.", "CORE");
            return;
        }
        if(!queue_.empty()) {
            auto ref = queue_.pop_front();
            if(ref) {
                ref->get_handled(*state_);
            }
        } 
        apply_event();
    });
}

void Broker::stop() {
    running_ = false;
    queue_.push_back(nullptr);
    work_guard_.reset();
}

void Broker::reset() {
    auto new_state = std::make_unique<InitBrokerState>(*this);
    queue_.clear();
    transition(std::move(new_state));
    set_uuid(UINT64_MAX);
}

void Broker::transition(std::unique_ptr<BrokerState> new_state) {
    state_ = std::move(new_state);
}

ba::ip::udp::endpoint Broker::endpoint() const { 
    return net_.local_endpoint();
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
                Logger::get_or().log(LogLevel::ERROR, "Send p2p failed with error: " + ec.message(), "NETWORK");
            }
            if(size != msg_size) {
                Logger::get_or().log(LogLevel::ERROR, "Failed to send p2p message fully", "NETWORK");
            }
            tx_buf->clear();
    });
}

void Broker::send_to_endpoint(const boost::asio::ip::udp::endpoint& ep, const BrokerMessage& msg) {
    auto tx_buf = net_.request_tx_buffer();
    tx_buf->resize(MAX_UDP_PACKET_SIZE);
    auto msg_size = msg.serialize(tx_buf);
    auto span = std::span<uint8_t>(tx_buf->data(), msg_size);
    net_.send_pt2pt(
        span, ep.address().to_string(), ep.port(),
        [msg_size, tx_buf = std::move(tx_buf)](boost::system::error_code ec, std::size_t size) mutable {
            if(ec) {
                Logger::get_or().log(LogLevel::ERROR, "Send p2p failed with error: " + ec.message(), "NETWORK");
            }
            if(size != msg_size) {
                Logger::get_or().log(LogLevel::ERROR, "Failed to send p2p message fully", "NETWORK");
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
            Logger::get_or().log(LogLevel::ERROR, "Send broadcast failed with error: " + ec.message(), "NETWORK");
        }
        if(size != msg_size) {
            Logger::get_or().log(LogLevel::ERROR, "Failed to send broadcast message fully", "NETWORK");
        }
        tx_buf->clear();
    });
}

void Broker::set_uuid(uint64_t uuid) {
    uuid_ = uuid;
}

uint64_t Broker::uuid() const {
    return uuid_;
}

ba::io_context& Broker::ctx() {
    return ctx_;
}

Broker::~Broker() {
    stop();
}

}