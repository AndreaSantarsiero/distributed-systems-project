#ifndef CHAT_TEST_MOCK_BROKER_HPP
#define CHAT_TEST_MOCK_BROKER_HPP

#include <gmock/gmock.h>
#include <memory>
#include "broker/i_broker.hpp"
#include "broker/state/broker_state.hpp"

namespace chat::broker::test {

class MockBroker : public chat::broker::IBroker {
public:
    MOCK_METHOD(void, reset, (), (override));
    MOCK_METHOD(void, transition, (std::shared_ptr<chat::broker::BrokerState> new_state), (override));
    MOCK_METHOD(ba::ip::udp::endpoint, endpoint, (), (const, override));
    MOCK_METHOD(void, send_to, (NetDescriptor to, const chat::Message& msg), (override));
    MOCK_METHOD(void, send_to_endpoint, (const boost::asio::ip::udp::endpoint& ep, const chat::Message& msg), (override));
    MOCK_METHOD(void, send_broadcast, (const chat::broker::BrokerMessage& msg), (override));
    MOCK_METHOD(std::shared_ptr<BrokerState>, get_state_handle, (), (override));
    MOCK_METHOD(uint64_t, seq, (), (const, override));
    MOCK_METHOD(void, set_uuid, (uint64_t uuid), (override));
    MOCK_METHOD(uint64_t, uuid, (), (const, override));
    MOCK_METHOD(boost::asio::io_context&, ctx, (), (override));
};

} // namespace chat::broker::test

#endif // CHAT_TEST_MOCK_BROKER_HPP
