#ifndef CHAT_BROKER_IBROKER_HPP
#define CHAT_BROKER_IBROKER_HPP

#include "common/protocol/broker_message.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/udp.hpp>
#include <memory>

namespace ba = boost::asio;

namespace chat::broker {

class BrokerState;

class IBroker {
public:
    virtual void reset() = 0;
    virtual void transition(std::shared_ptr<BrokerState> new_state) = 0;
    
    // Net
    virtual ba::ip::udp::endpoint endpoint() const = 0;
    virtual void send_to(NetDescriptor to, const Message& msg) = 0;
    virtual void send_to_endpoint(const boost::asio::ip::udp::endpoint& ep, const Message& msg) = 0;
    virtual void send_broadcast(const BrokerMessage& msg) = 0;
    
    // State management
    virtual std::shared_ptr<BrokerState> get_state_handle() = 0;
    virtual uint64_t seq() const = 0;
    virtual void set_uuid(uint64_t uuid) = 0;
    virtual uint64_t uuid() const = 0;

    virtual ba::io_context& ctx() = 0;

    virtual ~IBroker() = default;
};

} // namespace chat::broker

#endif // CHAT_BROKER_IBROKER_HPP
