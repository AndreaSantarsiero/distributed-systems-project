#include <boost/asio/ip/address_v6.hpp>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <thread>

#include "broker/state/mock_broker.hpp"
#include "broker/state/init_state.hpp"
#include "broker/state/leader_state.hpp"
#include "broker/state/worker_state.hpp"
#include "broker/config/broker_config.hpp"

using namespace chat::broker;
using namespace chat::broker::test;
using ::testing::_;
using ::testing::Invoke;
using ::testing::ReturnRef;
using ::testing::Return;
using ::testing::AtLeast;
using ::testing::AnyNumber;

class TestAccessor : public BrokerState {
public:
    static BrokerMap& get_map(BrokerState* state) {
        return static_cast<TestAccessor*>(state)->broker_map();
    }
};

class LeaderStateTest : public ::testing::Test {
protected:
    void SetUp() override {
        BrokerConfig::get_mut()._set_worker_liveness_timeout(std::chrono::milliseconds(50));
        BrokerConfig::get_mut()._set_append_t(std::chrono::milliseconds(30));
        BrokerConfig::get_mut()._set_min_brokers(3);
        // Init timers set high so they don't interfere when constructing InitBrokerState
        BrokerConfig::get_mut()._set_discovery_t(std::chrono::milliseconds(500));
        BrokerConfig::get_mut()._set_discovery_expire_min(std::chrono::milliseconds(1000));
        BrokerConfig::get_mut()._set_discovery_expire_max(std::chrono::milliseconds(1000));
    }
    
    boost::asio::io_context ctx;
    MockBroker mock;
};

// Test: if leader receives a LogAppend from another leader with a higher epoch,
// it yields leadership and transitions to WorkerState
TEST_F(LeaderStateTest, YieldsToHigherEpochLeader) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, BrokerDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8081));
    
    // Expect transition to WorkerState
    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::unique_ptr<BrokerState> new_state) {
        auto* worker = dynamic_cast<WorkerState*>(new_state.get());
        EXPECT_NE(worker, nullptr) << "Expected transition to WorkerState";
    }));

    auto leader = std::make_unique<LeaderState>(std::move(*init_state), 1, false);
    
    // Simulate incoming logappend from a different leader (uuid=2) at a higher epoch (epoch=2)
    auto msg = LogAppendMessage(2, 2, {});
    leader->on_logappend(msg);
}

// Test: leader ignores LogAppend from itself (prevents self-yield)
TEST_F(LeaderStateTest, IgnoresOwnLogAppend) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    auto leader = std::make_unique<LeaderState>(std::move(*init_state), 1, false);
    
    // No transition should happen when receiving our own LogAppend
    EXPECT_CALL(mock, transition(_)).Times(0);
    
    auto msg = LogAppendMessage(1, 1, {});
    leader->on_logappend(msg);
}

// Test: leader responds to discovery messages by sending a BrokerMapMessage
// to the sender's endpoint with an assigned UUID
TEST_F(LeaderStateTest, RespondsToDiscoveryWithMap) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    auto leader = std::make_unique<LeaderState>(std::move(*init_state), 1, true); // quiescent
    
    // Create a DiscoveryMessage from an endpoint
    DiscoveryMessage disc;
    auto sender_ep = boost::asio::ip::udp::endpoint(
        boost::asio::ip::make_address_v4("192.168.1.50"), 9000);
    disc.set_sender(sender_ep);
    
    // Expect the leader to respond with a BrokerMapMessage to the sender's endpoint
    EXPECT_CALL(mock, send_to_endpoint(sender_ep, _)).Times(1);
    
    leader->on_discovery(disc);
}

// Test: leader ignores stagnant LogAppend from lower epoch
TEST_F(LeaderStateTest, IgnoresLowerEpochLogAppend) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    auto leader = std::make_unique<LeaderState>(std::move(*init_state), 5, false);
    
    // No transition for a stale message from epoch 3 (lower than epoch 5)
    EXPECT_CALL(mock, transition(_)).Times(0);
    
    auto msg = LogAppendMessage(2, 3, {});
    leader->on_logappend(msg);
}

// Test: leader checks liveness of workers and removes them if they time out
TEST_F(LeaderStateTest, HandlesWorkerLivenessTimeout) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    
    // Setup a cluster with 3 brokers: 1 (leader), 2, 3
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, BrokerDescriptor(3, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(1, BrokerDescriptor(1, "127.0.0.1", 8082));

    auto leader = std::make_unique<LeaderState>(std::move(*init_state), 1, false);
    
    // Wait 30ms -> no one times out yet since timeout is 50ms
    ctx.run_for(std::chrono::milliseconds(30));

    // Broker 3 sends an ack to reset its liveness timer
    auto ack3 = LogAckMessage(3, 1, 0);
    leader->on_logack(ack3);
    
    // Wait another 30ms
    ctx.run_for(std::chrono::milliseconds(30));
    
    // Broker 2 should have been removed, broker 3 should still be there
    EXPECT_FALSE(TestAccessor::get_map(leader.get()).fetch(2).has_value());
    EXPECT_TRUE(TestAccessor::get_map(leader.get()).fetch(3).has_value());
}
