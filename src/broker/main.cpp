#include "broker/broker.hpp"
#include "common/utils/logger.hpp"
#include "broker/config/broker_config.hpp"
#include "broker/protocol/broker_message.hpp"

#include <boost/asio/signal_set.hpp>
#include <cstdlib>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc != 5) {
        chat::Logger::get_or().log(chat::LogLevel::ERROR, 
                        "Invalid arguments. Usage: " + std::string(argv[0]) + 
                            " <local_addr> <local_port> <broadcast_addr> <broadcast_port>", "CORE");
        return EXIT_FAILURE;
    }

    std::string local_addr = argv[1];
    uint16_t local_port    = static_cast<uint16_t>(std::atoi(argv[2]));
    std::string broad_addr = argv[3];
    uint16_t broad_port    = static_cast<uint16_t>(std::atoi(argv[4]));

    chat::Logger::get_or(chat::broker::BrokerConfig::get().log_level());
    chat::broker::Broker broker(local_addr, local_port, broad_addr, broad_port);
    boost::asio::signal_set signals(broker.ctx(), SIGINT, SIGTERM);

    signals.async_wait([&broker](boost::system::error_code, int) {
        chat::Logger::get_or().log(chat::LogLevel::INFO, "Shutting down...", "CORE");
        if (broker.uuid() != UINT64_MAX) {
            chat::Logger::get_or().log(chat::LogLevel::INFO, 
                "Broadcasting leave message (uuid=" + std::to_string(broker.uuid()) + ")", "CORE");
            broker.send_broadcast(chat::broker::BrokerLeaveMessage{broker.uuid()});
        }
        broker.stop();
    });

    broker.start();

    return EXIT_SUCCESS;
}