#include "network.hpp"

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
#include <iostream>

namespace chat {
 
Network::Network()
: factory_(std::make_unique<NetworkBufferFactory>()), thread_pool_(NETWORK_WORKERS), context_(ba::io_context(NETWORK_WORKERS)), socket_(context_), udp_rx_buf_size_(1024), read_handler_() {}

void Network::bind(std::string local_addr, uint16_t local_port, std::string multi_addr, uint16_t multicast_port) {
    if(socket_.is_open()) {
        try {
            socket_.close();
        } catch (boost::system::system_error& e) {
            std::cerr << "close() completed with exception: " << e.code() << " - " << e.what() << "\n";
        }
    }
    auto local_ad = ba::ip::make_address_v4(local_addr);
    auto local_ep = ba::ip::udp::endpoint(local_ad, local_port);
    socket_.open(local_ep.protocol());
    socket_.bind(local_ep);
    socket_.set_option(ba::ip::udp::socket::reuse_address(true));
    multi_ep_ = ba::ip::udp::endpoint(ba::ip::make_address_v4(multi_addr), multicast_port);
    socket_.set_option(ba::ip::multicast::join_group(multi_ep_.address()));
}

void Network::start_reading(std::move_only_function<void(NetworkBufferFactory::Value)> finish_handler) {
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

void Network::send_multi(std::span<uint8_t> data, std::move_only_function<void(boost::system::error_code, std::size_t)> handler) {   
    auto buf = ba::const_buffer(data.data(), data.size());
    ba::dispatch(context_, [this, buf, handler = std::move(handler)] mutable {
        socket_.async_send_to(buf, multi_ep_, [handler = std::move(handler)](boost::system::error_code ec, std::size_t sent) mutable{
            handler(ec, sent);
        });
    });
    
}

void Network::send_pt2pt(std::span<uint8_t> data, std::string remote_addr, uint16_t remote_port, std::move_only_function<void(boost::system::error_code, std::size_t)> handler) {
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
        std::cerr << "Could not fetch available size in socket\n";
        return;
    }
    auto rx_buf = factory_->get_or();
    rx_buf->resize(std::max(udp_rx_buf_size_, available));
    boost::asio::dispatch(context_, [this, rx_buf = std::move(rx_buf)]() mutable {
        auto io_buf = ba::buffer(rx_buf->data(), rx_buf->size());
        
        socket_.async_receive_from(io_buf, read_ep_, [this, rx_buf = std::move(rx_buf)](
            boost::system::error_code ec,
            std::size_t recv_bytes
        ) mutable {
            rx_buf->resize(recv_bytes);
            udp_rx_buf_size_ = std::max(udp_rx_buf_size_, recv_bytes);
            
            if(ec) {
                std::cerr << "Failed to read with ec: " << ec.value() << " - " << ec.message() << "\n";
                return;
            }
            std::cout << "Ep: " << read_ep_.address() << "/" << read_ep_.port() << "\n";

            if(recv_bytes == 0) {
                std::cerr << "Received 0 bytes\n";
            } else {
                read_handler_(std::move(rx_buf));
            }
            _read();
        });
    });
}

ba::io_context& Network::context() {
    return context_;
}

Network::~Network() {
    if(socket_.is_open()) {
        try {
            socket_.set_option(ba::ip::multicast::leave_group(multi_ep_.address()));
            socket_.close();
        } catch (boost::system::system_error& e) {
            std::cerr << "close() completed with exception: " << e.code() << " - " << e.what() << "\n";
        }
    }
    if(!context_.stopped()){
        context_.stop();
    }
}

}
