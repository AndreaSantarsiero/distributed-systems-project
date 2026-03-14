#include "network/network.hpp"

#include <boost/system/detail/error_code.hpp>
#include <iostream>
#include <thread>

using namespace std::chrono_literals;

int main(int argc, char** argv) {
    if(argc != 6) return -1;
    std::string local_addr(argv[1]);
    uint16_t local_port = std::atoi(argv[2]);
    std::string multi_addr(argv[3]);
    chat::Network n;
    n.bind(local_addr, local_port, multi_addr, local_port);
    n.start_reading([](chat::NetworkBufferFactory::Value b, boost::asio::ip::udp::endpoint sender) {
        std::cout << "Received " << b->size() << " bytes from " << sender << "!\n";
    });
    std::cout << "Bound callback\n";
    auto buf = n.request_tx_buffer();
    buf->resize(1024);
    std::cout << "Got buffer\n";
    auto data = std::vector<uint8_t>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    std::copy(data.begin(), data.end(), buf->begin());
    std::cout << "Prepared packet\n";
    for(;;) {
        n.send_broad(std::span<uint8_t>(buf->data(), data.size()), [](boost::system::error_code, std::size_t sent) {
            std::cout << "Sent " << sent << " bytes in broadcast!\n";
        });
        // n.send_pt2pt(std::span<uint8_t>(buf->data(), 2), other_addr, other_port, [](boost::system::error_code, std::size_t sent) {
        //     std::cout << "Sent " << sent << " bytes to!\n";
        // });
        std::this_thread::sleep_for(1000ms);
    }
    return 0;
}