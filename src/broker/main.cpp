#include "broker/broker.hpp"
#include "common/utils/logger.hpp"
#include "broker/config/broker_config.hpp"

#include <boost/asio/signal_set.hpp>
#include <cstdlib>
#include <string>

int main(int argc, char** argv) {
    auto& logger = chat::Logger::get_or(chat::LogLevel::DEBUG);
    chat::Logger::get_or().set_lvl(chat::LogLevel::DEBUG);
    logger.set_lvl(chat::broker::BrokerConfig::get().log_level());
    if (argc != 5) {
        logger.log(chat::LogLevel::ERROR, 
                        "Invalid arguments. Usage: " + std::string(argv[0]) + 
                            " <local_addr> <local_port> <broadcast_addr> <broadcast_port>", "CORE");
        return EXIT_FAILURE;
    }

    std::string local_addr = argv[1];
    uint16_t local_port    = static_cast<uint16_t>(std::atoi(argv[2]));
    std::string broad_addr = argv[3];
    uint16_t broad_port    = static_cast<uint16_t>(std::atoi(argv[4]));

    
    chat::broker::Broker broker(local_addr, local_port, broad_addr, broad_port);
    boost::asio::signal_set signals(broker.ctx(), SIGINT, SIGTERM);

    signals.async_wait([&broker, &logger](boost::system::error_code, int) {
        logger.log(chat::LogLevel::INFO, "Shutting down...", "CORE");
        if (broker.uuid() != UINT64_MAX) {
            logger.log(chat::LogLevel::INFO, 
                "Broadcasting leave message (uuid=" + std::to_string(broker.uuid()) + ")", "CORE");
            broker.send_broadcast(chat::broker::BrokerLeaveMessage{broker.uuid()});
        }
        broker.stop();
    });

    broker.start();

    return EXIT_SUCCESS;
}