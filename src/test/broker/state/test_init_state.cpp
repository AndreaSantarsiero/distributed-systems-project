#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <thread>

#include "broker/state/mock_broker.hpp"
#include "state/init_state.hpp"
#include "state/leader_state.hpp"
#include "state/worker_state.hpp"
#include "config/broker_config.hpp"

using namespace chat::broker;
using namespace chat::broker::test;
using ::testing::_;
using ::testing::Invoke;
using ::testing::ReturnRef;
using ::testing::Return;
using ::testing::AtLeast;
using ::testing::AnyNumber;

class InitStateTest : public ::testing::Test {
protected:
    void SetUp() override {
        BrokerConfig::get_mut()._set_discovery_t(std::chrono::milliseconds(20));
        BrokerConfig::get_mut()._set_discovery_expire_min(std::chrono::milliseconds(80));
        BrokerConfig::get_mut()._set_discovery_expire_max(std::chrono::milliseconds(100));
        BrokerConfig::get_mut()._set_min_brokers(3);
    }
    
    boost::asio::io_context ctx;
    MockBroker mock;
};

// Test: on creation, InitBrokerState immediately broadcasts a DiscoveryMessage
TEST_F(InitStateTest, BroadcastsDiscoveryOnStart) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));

    // Further broadcasts are scheduled asynchronously on the io_context
    EXPECT_CALL(mock, send_broadcast(_)).Times(AtLeast(1));

    auto state = std::make_unique<InitBrokerState>(mock);
}

// Test: if no leader responds within expire duration, transition to Leader
TEST_F(InitStateTest, TransitionsToLeaderOnTimeout) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(0));
    // Discovery broadcasts fire every 20ms; multiple will fire before the expire timer (80-100ms)
    EXPECT_CALL(mock, send_broadcast(_)).Times(AtLeast(1));
    // handle_first_node() calls set_uuid(1)
    EXPECT_CALL(mock, set_uuid(1)).Times(1);
    
    // Expect transition to a quiescent LeaderState at epoch 1
    EXPECT_CALL(mock, transition(_))
        .WillOnce(Invoke([](std::unique_ptr<BrokerState> new_state) {
            auto* leader = dynamic_cast<LeaderState*>(new_state.get());
            EXPECT_NE(leader, nullptr) << "Expected transition to LeaderState";
        }));

    auto state = std::make_unique<InitBrokerState>(mock);
    
    // run_for processes timer callbacks; the expire timer fires at 80-100ms
    // and handle_first_node() creates a quiescent LeaderState(epoch=1)
    ctx.run_for(std::chrono::milliseconds(200));
}

// Test: if a leader responds with a BrokerMapMessage, the broker stores the map and acks
TEST_F(InitStateTest, ReceivesMapAndAcks) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1234));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AtLeast(1));
    // on_map() calls set_uuid(assigned) 
    EXPECT_CALL(mock, set_uuid(1234)).Times(1);
    // on_map() sends MapAckMessage back to the leader's endpoint
    EXPECT_CALL(mock, send_to_endpoint(_, _)).Times(1);

    auto state = std::make_unique<InitBrokerState>(mock);
    
    // Simulate leader responding with a BrokerMapMessage
    auto e1 = BrokerDescriptor(1, "127.0.0.1", 8000);
    auto e2 = BrokerDescriptor(1234, "127.0.0.1", 8001);
    auto msg = BrokerMapMessage(1234, 1, 1, {e1, e2});
    state->on_map(msg);
    
    // After on_map, map_received_ is true
    // The state does NOT transition yet, it waits for the join commit from the leader
}

// Test: if a leader responds with a BrokerMapMessage and subsequently a LogAppendMessage,
// the node should transition to WorkerState to formally join the network operations
TEST_F(InitStateTest, TransitionsToWorkerOnLogAppend) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1234));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AtLeast(1));
    EXPECT_CALL(mock, set_uuid(1234)).Times(1);
    EXPECT_CALL(mock, send_to_endpoint(_, _)).Times(1);
    
    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::unique_ptr<BrokerState> new_state) {
        auto* worker = dynamic_cast<WorkerState*>(new_state.get());
        EXPECT_NE(worker, nullptr) << "Expected transition to WorkerState";
    }));

    auto state = std::make_unique<InitBrokerState>(mock);
    
    // Simulate leader responding with a BrokerMapMessage
    auto e1 = BrokerDescriptor(1, "127.0.0.1", 8000);
    auto e2 = BrokerDescriptor(1234, "127.0.0.1", 8001);
    auto msg_map = BrokerMapMessage(1234, 1, 1, {e1, e2});
    state->on_map(msg_map);
    
    // After storing the map, the node receives a LogAppend from the leader indicating the network is proceeding
    auto append_msg = LogAppendMessage(1, 1, {});
    state->on_logappend(append_msg);
}

