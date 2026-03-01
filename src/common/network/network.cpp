#include "network.hpp"
#include <boost/asio/connect.hpp>
#include <boost/asio/ip/udp.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/write.hpp>
#include <boost/asio/read.hpp>
#include <iostream>
#include <cstring>
#if defined(_WIN32)
#  include <winsock2.h>
#else
#  include <arpa/inet.h>
#endif



namespace net {

    // UDP implementation
    Network::Network(asio::io_context &io, Config cfg)
        : io_(io), cfg_(std::move(cfg)),
        udp_socket_(io_, udp::endpoint(asio::ip::make_address(cfg_.bind_address), cfg_.bind_port))
    {
        // enable socket options
        error_code ec;
        udp_socket_.set_option(asio::socket_base::reuse_address(true), ec);
        udp_socket_.set_option(asio::socket_base::broadcast(true), ec);
    }


    Network::~Network() {
        stop();
    }


    void Network::start() {
        do_receive_udp();
    }


    void Network::stop() {
        error_code ec;
        udp_socket_.close(ec);
        for (auto &acc : acceptors_) {
            acc->close(ec);
        }
        acceptors_.clear();
    }


    void Network::broadcast(const Message &msg, UdpSendHandler on_done) {
        udp::endpoint dest(asio::ip::make_address(cfg_.broadcast_address), cfg_.broadcast_port);
        udp_socket_.async_send_to(asio::buffer(msg), dest,
            [on_done](error_code ec, std::size_t /*bytes*/) {
                if (on_done) on_done(ec);
            });
    }


    void Network::do_receive_udp() {
        udp_socket_.async_receive_from(
            asio::buffer(udp_recv_buffer_), udp_recv_endpoint_,
            [this](error_code ec, std::size_t bytes) {
                if (!ec && receive_handler_) {
                    Message m(udp_recv_buffer_.data(), bytes);
                    receive_handler_(m, udp_recv_endpoint_);
                }
                // continue listening unless stopped
                if (!ec) do_receive_udp();
            });
    }



    // TCP implementation
    void Network::connect(const std::string &host, uint16_t port, TcpConnectHandler handler) {
        tcp::resolver resolver(io_);
        auto endpoints = resolver.resolve(host, std::to_string(port));
        auto socket = std::make_shared<tcp::socket>(io_);
        asio::async_connect(*socket, endpoints,
            [this, socket, handler](error_code ec, const tcp::endpoint &) {
                if (ec) {
                    if (handler) handler(ec, nullptr);
                } else {
                    auto session = std::make_shared<TcpSession>(std::move(*socket));
                    if (handler) handler(ec, session);
                }
            });
    }


    void Network::listen_tcp(uint16_t port, TcpAcceptHandler on_accept) {
        auto acceptor = std::make_unique<tcp::acceptor>(io_);
        tcp::endpoint ep(tcp::v4(), port);
        error_code ec;
        acceptor->open(ep.protocol(), ec);
        acceptor->set_option(asio::socket_base::reuse_address(true), ec);
        acceptor->bind(ep, ec);
        acceptor->listen(asio::socket_base::max_listen_connections, ec);

        auto accept_loop = [this, acceptor_ptr = acceptor.get(), on_accept](auto &&self) -> void {
            acceptor_ptr->async_accept(
                [this, on_accept, acceptor_ptr, &self](error_code ec, tcp::socket socket) {
                    if (!ec) {
                        auto session = std::make_shared<TcpSession>(std::move(socket));
                        if (on_accept) on_accept(session);
                    }
                    // continue accepting
                    self(self);
                });
        };


        acceptors_.push_back(std::move(acceptor));
        accept_loop(accept_loop);
    }


    TcpSession::TcpSession(tcp::socket socket)
        : socket_(std::move(socket))
    {}


    TcpSession::~TcpSession() {
        close();
    }


    void TcpSession::async_send(const Message &msg, TcpSendHandler on_done) {
        // prepare a single contiguous buffer holding header + payload to guarantee lifetime
        uint32_t len = static_cast<uint32_t>(msg.size());
        uint32_t network_len = htonl(len);
        auto out = std::make_shared<std::vector<char>>(sizeof(network_len) + msg.size());
        std::memcpy(out->data(), &network_len, sizeof(network_len));
        std::memcpy(out->data() + sizeof(network_len), msg.data(), msg.size());

        asio::async_write(socket_, asio::buffer(*out),
            [out, on_done](error_code ec, std::size_t /*bytes*/) {
                if (on_done) on_done(ec);
            });
    }


    void TcpSession::async_receive(TcpReceiveHandler on_msg) {
        auto self = shared_from_this();
        do_read_header([this, self, on_msg](error_code ec, std::size_t length) {
            if (ec) {
                if (on_msg) on_msg(ec, {});
                return;
            }
            do_read_body(length, on_msg);
        });
    }


    void TcpSession::do_read_header(TcpHeaderHandler on_header) {
        auto self = shared_from_this();
        read_buffer_.resize(sizeof(uint32_t));
        asio::async_read(socket_, asio::buffer(read_buffer_),
            [this, self, on_header](error_code ec, std::size_t /*bytes*/) {
                if (ec) {
                    on_header(ec, 0);
                    return;
                }
                uint32_t netlen;
                std::memcpy(&netlen, read_buffer_.data(), sizeof(netlen));
                uint32_t len = ntohl(netlen);
                on_header(ec, len);
            });
    }


    void TcpSession::do_read_body(std::size_t length, TcpReceiveHandler on_msg) {
        auto self = shared_from_this();
        read_buffer_.resize(length);
        asio::async_read(socket_, asio::buffer(read_buffer_),
            [this, self, on_msg](error_code ec, std::size_t /*bytes*/) {
                Message msg;
                if (!ec) {
                    msg.assign(read_buffer_.data(), read_buffer_.size());
                }
                if (on_msg) on_msg(ec, msg);
                // if no error, automatically wait for next message
                if (!ec) {
                    async_receive(on_msg);
                }
            });
    }


    void TcpSession::close() {
        error_code ec;
        socket_.shutdown(tcp::socket::shutdown_both, ec);
        socket_.close(ec);
    }
}
