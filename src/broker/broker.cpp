#include "broker/broker.hpp"
#include "broker/protocol/broker_deserializer.hpp"
#include "broker/protocol/broker_deserializer.hpp"
#include "broker/state/broker_state.hpp"
#include "broker/state/init_state.hpp"
#include "common/utils/logger.hpp"

#include <boost/asio/associated_allocator.hpp>
#include <boost/asio/dispatch.hpp>
#include <boost/asio/strand.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/udp.hpp>

#include <chrono>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <thread>


namespace chat::broker {

Broker::Broker(std::string local_addr, uint16_t local_port, std::string multi_addr, uint16_t multicast_port)
: running_(false)
, uuid_(UINT64_MAX)
, current_iter_(0)
, ctx_(1)
, state_(nullptr)
, seq_(0)
, net_() {
    net_.bind(local_addr, local_port, multi_addr, multicast_port);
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
                auto current_iter = iter();
                ba::dispatch(ctx_, [this, current_iter, msg = std::move(msg)]() mutable {
                    if(!running_ || iter() != current_iter) return;
                    apply_event(std::move(msg));
                });
            }
        }
    });
    Logger::get_or().log(LogLevel::INFO, "Broker entering main message loop.", "CORE");
    reset();
    running_ = true;
    while(running_) {
        ctx_.poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

void Broker::apply_event(std::unique_ptr<BrokerMessage> msg) {
    msg->get_handled(*state_);
}

void Broker::stop() {
    running_ = false;
    new_iter();
    ctx_.stop();
}

std::size_t Broker::iter() {
    return current_iter_;
}

void Broker::new_iter() {
    current_iter_++;
}

void Broker::reset() {
    transition(std::make_shared<InitState>(*this));
    new_iter();
    set_uuid(UINT64_MAX);
}

void Broker::transition(std::shared_ptr<BrokerState> new_state) {
    Logger::get_or().log(LogLevel::INFO, "Executing transition to new state: "+new_state->name(), "CORE");
    if(state_) {
        state_->stop_timers();
    }
    state_ = new_state;
    seq_++;
    state_->restart_timers();
}

ba::ip::udp::endpoint Broker::endpoint() const { 
    return net_.local_endpoint();
}

void Broker::send_to(NetDescriptor to, const Message& msg) {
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

void Broker::send_to_endpoint(const boost::asio::ip::udp::endpoint& ep, const Message& msg) {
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

std::shared_ptr<BrokerState> Broker::get_state_handle() {
    return state_;
}

uint64_t Broker::seq() const {
    return seq_;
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