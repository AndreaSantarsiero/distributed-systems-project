#ifndef BROKER_NETWORK_H
#define BROKER_NETWORK_H

#include "common/utils/cached_factory.hpp"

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

#define MAX_UDP_PACKET_SIZE 0x1000
#define NETWORK_WORKERS 4

namespace chat::broker {

namespace ba = boost::asio;

using Buffer = std::vector<uint8_t>;
using NetworkBufferFactory = CachedFactory<Buffer>;

using PacketHandler = std::move_only_function<void(NetworkBufferFactory::Value, ba::ip::udp::endpoint sender)>;

class Network {
    public:
        Network();
        void bind(std::string local_addr, uint16_t local_port, std::string multi_addr, uint16_t multicast_port);
        void start_reading(PacketHandler packet_handler);
        NetworkBufferFactory::Value request_tx_buffer();
        void send_broad(std::span<uint8_t> data, std::move_only_function<void(boost::system::error_code, std::size_t)> handler);
        void send_pt2pt(std::span<uint8_t> data, const std::string& remote_addr, uint16_t remote_port, std::move_only_function<void(boost::system::error_code, std::size_t)> handler);
        ba::io_context& context();
        ba::ip::udp::endpoint local_endpoint() const;
        ~Network();
    private:
        void _read();

        std::shared_ptr<NetworkBufferFactory> factory_;
        std::size_t udp_rx_buf_size_;
        PacketHandler read_handler_;

        std::vector<std::jthread> thread_pool_;
        ba::io_context context_;
        ba::ip::udp::socket socket_;
        ba::ip::udp::endpoint local_ep_;
        ba::ip::udp::endpoint broadcast_ep_;
};

} //namespace chat::broker

#endif //BROKER_NETWORK_H