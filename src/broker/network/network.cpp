#include "broker/network/network.hpp"
#include "common/utils/logger.hpp"

#include <boost/asio/dispatch.hpp>
#include <boost/asio/buffer.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/address_v4.hpp>
#include <boost/asio/ip/basic_endpoint.hpp>
#include <boost/asio/ip/multicast.hpp>
#include <boost/asio/socket_base.hpp>
#include <boost/system/detail/error_code.hpp>
#include <boost/system/system_error.hpp>

#include <cstddef>

namespace chat::broker {
 
Network::Network()
: factory_(std::make_unique<NetworkBufferFactory>()), udp_rx_buf_size_(1024), read_handler_(), thread_pool_(NETWORK_WORKERS), context_(ba::io_context(NETWORK_WORKERS)), socket_(context_) {}

void Network::bind(std::string local_addr, uint16_t local_port, std::string broad_addr, uint16_t broad_port) {
    if(socket_.is_open()) {
        try {
            socket_.close();
        } catch (boost::system::system_error& e) {
            Logger::get_or().log(LogLevel::ERROR, "Failed to close existing socket: " + e.code().message(), "NETWORK");
        }
    }
    auto any_ad = ba::ip::address_v4::any();
    auto local_ep = ba::ip::udp::endpoint(any_ad, local_port);
    local_ep_ = ba::ip::udp::endpoint(ba::ip::make_address_v4(local_addr), local_port);
    socket_.open(ba::ip::udp::v4());
    socket_.set_option(ba::socket_base::reuse_address(true));
    socket_.bind(local_ep);
    broadcast_ep_ = ba::ip::udp::endpoint(ba::ip::make_address_v4(broad_addr), broad_port);
    socket_.set_option(ba::socket_base::broadcast(true));
    Logger::get_or().log(LogLevel::INFO, "Socket bound to " + socket_.local_endpoint().address().to_string() + ":" + std::to_string(socket_.local_endpoint().port()), "NETWORK");
}

void Network::start_reading(PacketHandler finish_handler) {
    read_handler_ = std::move(finish_handler);
    ba::dispatch(context_, [this](){
        for(int i = 0; i < NETWORK_WORKERS; i++) {
            _read();
        }
    });
    for(int i = 0; i < NETWORK_WORKERS; i++) {
        thread_pool_.emplace_back([this](){
            context_.run();
        });
    }
}

NetworkBufferFactory::Value Network::request_tx_buffer() {
    return factory_->get_or();
}

void Network::send_broad(std::span<uint8_t> data, std::move_only_function<void(boost::system::error_code, std::size_t)> handler) {   
    auto buf = ba::const_buffer(data.data(), data.size());
    ba::dispatch(context_, [this, buf, handler = std::move(handler)] mutable {
        socket_.async_send_to(buf, broadcast_ep_, [handler = std::move(handler)](boost::system::error_code ec, std::size_t sent) mutable{
            handler(ec, sent);
        });
    });
    
}

void Network::send_pt2pt(std::span<uint8_t> data, const std::string& remote_addr, uint16_t remote_port, std::move_only_function<void(boost::system::error_code, std::size_t)> handler) {
    auto buf = ba::const_buffer(data.data(), data.size());
    auto ep = ba::ip::udp::endpoint(ba::ip::make_address_v4(remote_addr), remote_port);
    ba::dispatch(context_, [this, buf, ep, handler = std::move(handler)] mutable {
        socket_.async_send_to(buf, ep, [handler = std::move(handler)](boost::system::error_code ec, std::size_t sent) mutable {
            handler(ec, sent);
        });
    });
}

void Network::_read() {
    boost::system::error_code ec;
    const auto available = socket_.available(ec);
    if (ec) {
        Logger::get_or().log(LogLevel::ERROR, "Failed to check available bytes in socket: " + ec.message(), "NETWORK");
        return;
    }
    auto rx_buf = factory_->get_or();
    rx_buf->resize(std::max(udp_rx_buf_size_, available));
    auto sender_ep = std::make_shared<ba::ip::udp::endpoint>();
    boost::asio::dispatch(context_, [this, rx_buf = std::move(rx_buf), sender_ep]() mutable {
        auto io_buf = ba::buffer(rx_buf->data(), rx_buf->size());
        
        socket_.async_receive_from(io_buf, *sender_ep, [this, rx_buf = std::move(rx_buf), sender_ep](
            boost::system::error_code ec,
            std::size_t recv_bytes
        ) mutable {
            rx_buf->resize(recv_bytes);
            udp_rx_buf_size_ = std::max(udp_rx_buf_size_, recv_bytes);
            
            if(ec) {
                if (ec != boost::asio::error::operation_aborted && ec != boost::asio::error::bad_descriptor) {
                    Logger::get_or().log(LogLevel::ERROR, "Failed to receive data: " + ec.message(), "NETWORK");
                    _read();
                }
                return;
            }

            if(recv_bytes == 0) {
                Logger::get_or().log(LogLevel::ERROR, "Received 0 bytes", "NETWORK");
            } else if (*sender_ep == local_ep_) {
            } else {
                Logger::get_or().log(LogLevel::DEBUG, "Packet from (" + sender_ep->address().to_string() + ":" + std::to_string(sender_ep->port()) + "), of size: "+std::to_string(recv_bytes), "NETWORK");
                read_handler_(std::move(rx_buf), *sender_ep);
            }
            _read();
        });
    });
}

ba::io_context& Network::context() {
    return context_;
}

ba::ip::udp::endpoint Network::local_endpoint() const {
    return local_ep_;
}

Network::~Network() {
    if(socket_.is_open()) {
        try {
            socket_.set_option(ba::socket_base::broadcast(false));
            socket_.close();
        } catch (boost::system::system_error& e) {
            Logger::get_or().log(LogLevel::ERROR, "Failed to close socket: " + e.code().message(), "NETWORK");
        }
    }
    if(!context_.stopped()){
        context_.stop();
    }
    for (auto& t : thread_pool_) {
        if (t.joinable()) {
            t.join();
        }
    }
}

}
