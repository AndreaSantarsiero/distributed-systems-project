#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "broker/state/mock_broker.hpp"
#include "broker/state/broker_state.hpp"
#include "common/protocol/broker_message.hpp"

using namespace chat::broker;
using namespace chat::broker::test;
using ::testing::ReturnRef;
using ::testing::Return;

namespace chat::broker {

// A concrete implementation of BrokerState to test its protected methods
class TestableBrokerState : public BrokerState {
public:
    TestableBrokerState(IBroker& broker) : BrokerState(broker) {}
    
    constexpr std::string name() const override {
        return "TestableBrokerState";
    }

    // Expose protected methods for testing
    void public_apply_entry(const Entry& entry) {
        apply_entry(entry);
    }
    
    BrokerMap& get_broker_map() {
        return broker_map();
    }

    void on_clientsendreq(const ClientSendRequestMessage& msg) override {
        (void) msg;
    }
};

class BrokerStateTest : public ::testing::Test {
protected:
    boost::asio::io_context ctx;
    MockBroker mock;
};

// Test: apply_entry correctly adds and removes brokers from the network map
TEST_F(BrokerStateTest, AppliesJoinAndLeaveEntries) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    TestableBrokerState state(mock);
    
    NetDescriptor new_broker(5, "127.0.0.1", 8080);
    Entry join_entry(1, 1, 0, 0, new_broker);
    
    // Applying the JOIN entry should ADD the broker to the map
    state.public_apply_entry(join_entry);
    
    EXPECT_TRUE(state.get_broker_map().fetch(5).has_value()) << "Broker 5 should be in the map after JOIN entry";
    
    Entry leave_entry(1, 2, 0, 0, uint64_t(5));
    state.public_apply_entry(leave_entry);
    
    EXPECT_FALSE(state.get_broker_map().fetch(5).has_value()) << "Broker 5 should be removed from the map after LEAVE entry";
}

}