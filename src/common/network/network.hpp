#ifndef COMMON_NETWORK_H
#define COMMON_NETWORK_H

#include "utils/cached_factory.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/udp.hpp>
#include <boost/asio/ip/address_v4.hpp>
#include <boost/system/detail/error_code.hpp>
#include <thread>
#include <vector>

#define NETWORK_WORKERS_PER_SOCK 1

namespace chat {

namespace ba = boost::asio;

using Buffer = std::vector<uint8_t>;
using NetworkBufferFactory = CachedFactory<Buffer>;

class Network {
    public:
        Network();
        void bind(std::string local_addr, uint16_t local_port, std::string multi_addr, uint16_t multicast_port);
        void start_reading(std::move_only_function<void(NetworkBufferFactory::Value)> packet_handler);
        NetworkBufferFactory::Value request_tx_buffer();
        void send_multi(std::span<uint8_t> data, std::move_only_function<void(boost::system::error_code, std::size_t)> handler);
        void send_pt2pt(std::span<uint8_t> data, std::string remote_addr, uint16_t remote_port, std::move_only_function<void(boost::system::error_code, std::size_t)> handler);
        ba::io_context& context();
        ~Network();
    private:
        void _read_multicast();
        void _read_unicast();
        std::shared_ptr<NetworkBufferFactory> factory_;
        std::vector<std::jthread> thread_pool_;
        ba::io_context context_;
        ba::ip::udp::socket unicast_socket_;
        ba::ip::udp::socket multicast_socket_;
        ba::ip::udp::endpoint local_ep_;
        ba::ip::udp::endpoint multi_ep_;
        ba::ip::udp::endpoint read_ep_;
        std::size_t udp_rx_buf_size_;
        std::move_only_function<void(NetworkBufferFactory::Value)> read_handler_;
};

};

#endif