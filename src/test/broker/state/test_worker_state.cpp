#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <thread>

#include "broker/state/mock_broker.hpp"
#include "broker/state/init_state.hpp"
#include "broker/state/worker_state.hpp"
#include "broker/state/candidate_state.hpp"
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

class WorkerStateTest : public ::testing::Test {
protected:
    void SetUp() override {
        BrokerConfig::get_mut()._set_election_timeout_min(std::chrono::milliseconds(80));
        BrokerConfig::get_mut()._set_election_timeout_max(std::chrono::milliseconds(100));
        // Init timers set high so they don't interfere when constructing InitBrokerState
        BrokerConfig::get_mut()._set_discovery_t(std::chrono::milliseconds(500));
        BrokerConfig::get_mut()._set_discovery_expire_min(std::chrono::milliseconds(1000));
        BrokerConfig::get_mut()._set_discovery_expire_max(std::chrono::milliseconds(1000));
    }
    
    boost::asio::io_context ctx;
    MockBroker mock;
};

// Test: if a worker doesn't receive any LogAppend from the leader within the
// election timeout, it transitions to CandidateState and initiates an election
TEST_F(WorkerStateTest, TransitionsToCandidateOnTimeout) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, BrokerDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8081));
    auto worker = std::make_unique<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/1);
    
    init_state.reset();
    
    // Expect transition to CandidateState after the election timeout fires
    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::unique_ptr<BrokerState> new_state) {
        auto* candidate = dynamic_cast<CandidateState*>(new_state.get());
        EXPECT_NE(candidate, nullptr) << "Expected transition to CandidateState";
    }));

    // Let the io_context run long enough for the election timeout to fire (80-100ms)
    ctx.run_for(std::chrono::milliseconds(200));
}

// Test: a worker receiving a LogAppend from a higher epoch with a different leader
// detects the out-of-sync and resets
TEST_F(WorkerStateTest, ResetsOnHigherEpochFromDifferentLeader) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, BrokerDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8081));
    auto worker = std::make_unique<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/1);
    
    init_state.reset();

    // LogAppend from leader uuid=5 (not our leader) at epoch 2 (higher than ours)
    EXPECT_CALL(mock, reset()).Times(1);
    
    auto msg = LogAppendMessage(5, 2, {});
    worker->on_logappend(msg);
}

// Test: a worker receiving a LogAppend heartbeat from its own leader resets the election timer
TEST_F(WorkerStateTest, HeartbeatResetsElectionTimer) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    // The worker should ack the heartbeat, sending a LogAckMessage to the leader
    EXPECT_CALL(mock, send_to(_, _)).Times(AtLeast(1));
    EXPECT_CALL(mock, reset()).Times(0);
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, BrokerDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8081));
    auto worker = std::make_unique<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/1);
    
    init_state.reset();
    
    // No transition should happen because we keep sending heartbeats
    EXPECT_CALL(mock, transition(_)).Times(0);
    
    // Send heartbeats every 30ms (within the 80-100ms election timeout)
    for (int i = 0; i < 5; i++) {
        auto heartbeat = LogAppendMessage(1, 1, {});
        worker->on_logappend(heartbeat);
        ctx.run_for(std::chrono::milliseconds(30));
    }
    // After 150ms of heartbeats every 30ms, no election should have been triggered
}

// Test: a worker should completely ignore a LogAppend from an OLDER epoch
// This test exposes a bug where WorkerState accepts packets with epoch < current_epoch()
TEST_F(WorkerStateTest, IgnoresStaleLogAppend) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, BrokerDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8081));
    auto worker = std::make_unique<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/5);

    init_state.reset();
    
    // A LogAppend from an older epoch should be dropped silently -> no reset, no transition, no send_to
    EXPECT_CALL(mock, send_to(_, _)).Times(0);
    EXPECT_CALL(mock, reset()).Times(0);
    EXPECT_CALL(mock, transition(_)).Times(0);
    
    auto msg = LogAppendMessage(1, 3, {});
    worker->on_logappend(msg);
}
