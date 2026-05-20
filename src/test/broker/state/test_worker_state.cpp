#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <string>

#include "broker/state/mock_broker.hpp"
#include "broker/state/init_state.hpp"
#include "broker/state/worker_state.hpp"
#include "broker/state/candidate_state.hpp"
#include "broker/state/voter_state.hpp"
#include "broker/config/broker_config.hpp"
#include "common/protocol/broker_message.hpp"

using namespace chat::broker;
using namespace chat::broker::test;
using ::testing::_;
using ::testing::Invoke;
using ::testing::ReturnRef;
using ::testing::Return;
using ::testing::AtLeast;
using ::testing::AnyNumber;

namespace chat::broker {

class TestAccessor : public BrokerState {
public:
    static BrokerMap& get_map(BrokerState* state) {
        return static_cast<TestAccessor*>(state)->broker_map();
    }
    static BrokerMap& get_client_map(BrokerState* state) {
        return static_cast<TestAccessor*>(state)->client_map();
    }
    static LogState& get_log(BrokerState* state) {
        return static_cast<TestAccessor*>(state)->log();
    }
    static bool get_quiescent(BrokerState* state) {
        return static_cast<TestAccessor*>(state)->is_quiescent();
    }
    static void make_quiescence(BrokerState* state) {
        static_cast<TestAccessor*>(state)->enter_quiescence();
    }
    static void make_nonquiescence(BrokerState* state) {
        static_cast<TestAccessor*>(state)->leave_quiescence();
    }
};

class WorkerStateTest : public ::testing::Test {
protected:
    void SetUp() override {
        BrokerConfig::get_mut()._set_election_timeout_min(std::chrono::milliseconds(80));
        BrokerConfig::get_mut()._set_election_timeout_max(std::chrono::milliseconds(100));
        // Init timers set high so they don't interfere when constructing InitState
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
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8081));
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(worker));
    worker->restart_timers();
    
    init_state.reset();
    
    // Expect transition to CandidateState after the election timeout fires
    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::shared_ptr<BrokerState> new_state) {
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
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8081));
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(worker));

    init_state.reset();

    // LogAppend from leader uuid=5 (not our leader) at epoch 2 (higher than ours)
    EXPECT_CALL(mock, reset()).Times(1);
    
    auto msg = LogAppendMessage(5, 2, 0, {});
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
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8081));
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(worker));
    worker->restart_timers();

    init_state.reset();
    

    auto latest = TestAccessor::get_log(worker.get()).latest_committed();
    Logger::get_or().log(LogLevel::WARN, "Latest worker index: "+std::to_string(latest), "TEST");
    // No transition should happen because we keep sending heartbeats
    EXPECT_CALL(mock, transition(_)).Times(0);
    
    // Send heartbeats every 30ms (within the 80-100ms election timeout)
    for (int i = 0; i < 5; i++) {
        auto heartbeat = LogAppendMessage(1, 1, 0, {});
        worker->on_logappend(heartbeat);
        ctx.run_for(std::chrono::milliseconds(30));
    }
    // After 150ms of heartbeats every 30ms, no election should have been triggered
}

// Test: a worker should completely ignore a LogAppend from an older epoch
TEST_F(WorkerStateTest, IgnoresStaleLogAppend) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8081));
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/5);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(worker));

    init_state.reset();
    
    // A LogAppend from an older epoch should be dropped silently -> no reset, no transition, no send_to
    EXPECT_CALL(mock, send_to(_, _)).Times(0);
    EXPECT_CALL(mock, reset()).Times(0);
    EXPECT_CALL(mock, transition(_)).Times(0);
    
    auto msg = LogAppendMessage(1, 3, 1, {});
    worker->on_logappend(msg);
}

// Test: Worker appends entries to its log and sends an ack to the leader
TEST_F(WorkerStateTest, WorkerAppendsAndAcksLog) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(3, NetDescriptor(3, "127.0.0.1", 8082));
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(worker));

    EndQuiescenceMessage msg_q(2);
    worker->on_endquiescence(msg_q);
    // We expect the worker to send a LogAckMessage back
    EXPECT_CALL(mock, send_to(::testing::_, ::testing::A<const Message&>())).Times(AnyNumber());
    
    std::vector<Entry> to_append;
    to_append.emplace_back(2, 1, 0, 0, ChatMessage("msg1", 1, 2));
    to_append.emplace_back(2, 2, 0, 0, ChatMessage("msg2", 1, 2));
    
    auto msg = LogAppendMessage(1, 2, 0, std::move(to_append));
    worker->on_logappend(msg);
    Logger::get_or().log(LogLevel::INFO, "Map size: "+ std::to_string(TestAccessor::get_map(worker.get()).size()), "TEST");
    
    EXPECT_EQ(TestAccessor::get_log(worker.get()).latest_log_index(), 2u) << "Worker should have appended two entries (indexes 1 and 2)";
}

// Test: Worker commits entries upon receiving LogCommitMessage
TEST_F(WorkerStateTest, WorkerCommitsOnLogCommit) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_to(_, _)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8081));
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(worker));

    // Append manually first
    TestAccessor::get_log(worker.get()).append_message(Entry(1, 1, 0, 0, ChatMessage("msg1", 1, 2)));
    TestAccessor::get_log(worker.get()).append_message(Entry(1, 2, 0, 0, ChatMessage("msg2", 1, 2)));
    EXPECT_EQ(TestAccessor::get_log(worker.get()).latest_committed(), 0u) << "Log shouldn't be committed yet, 0 means no entries committed";
    
    auto msg = LogCommitMessage(1, 1, 2);
    worker->on_logcommit(msg);
    
    EXPECT_EQ(TestAccessor::get_log(worker.get()).latest_committed(), 2u) << "Worker should have committed up to index 2";
}

// Test: Worker routes NewChatMessage to the leader
TEST_F(WorkerStateTest, WorkerRoutesNewMessage) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(3, "127.0.0.1", 8082));
    TestAccessor::get_client_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8081));
    TestAccessor::make_nonquiescence(init_state.get());
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(worker));

    // Expect the worker to forward to leader (uuid 1)
    EXPECT_CALL(mock, send_to(::testing::Property(&NetDescriptor::uuid, 1), ::testing::A<const Message&>())).Times(1);
    
    auto msg = ClientSendRequestMessage(1, 1, "routed message");
    worker->on_clientsendreq(msg);
}

// Test: Worker transitions to VoterState on receiving a valid RequestVoteMessage
TEST_F(WorkerStateTest, WorkerBecomesVoter) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_to(_, _)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(3, NetDescriptor(3, "127.0.0.1", 8082));
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), /*leader=*/1, /*epoch=*/1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(worker));

    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::shared_ptr<BrokerState> new_state) {
        auto* voter = dynamic_cast<chat::broker::VoterState*>(new_state.get());
        EXPECT_NE(voter, nullptr) << "Expected transition to VoterState";
    }));
    
    // Another broker (uuid 3) starts an election with term 2
    auto msg = RequestVoteMessage(3, 2, 5, 10);
    worker->on_requestvote(msg);
}

// Test: Worker forwards BrokerLeaveMessage to the leader
TEST_F(WorkerStateTest, WorkerForwardsLeaveToLeader) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080)); // Leader
    
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), 1, 1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(worker));

    EXPECT_CALL(mock, send_to(::testing::Property(&NetDescriptor::uuid, 1), ::testing::A<const Message&>())).Times(1);
    
    worker->on_leave(BrokerLeaveMessage(3));
}

// Test: Worker resets quiescent_ flag on EndQuiescenceMessage
TEST_F(WorkerStateTest, WorkerExitsQuiescence) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), 1, 1);
    
    worker->on_endquiescence(EndQuiescenceMessage(2));
    EXPECT_EQ(TestAccessor::get_log(worker.get()).current_epoch(), 2u) << "Epoch should be updated upon ending quiescence";
}

// Test: Worker appends retransmitted entries to log and sends acks
TEST_F(WorkerStateTest, WorkerAppendsRetransmittedEntries) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080));
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), 1, 1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(worker));

    std::vector<Entry> missing_entries;
    missing_entries.emplace_back(1, 1, 0, 0, ChatMessage("msg1", 1, 2));
    
    EXPECT_CALL(mock, send_to(::testing::Property(&NetDescriptor::uuid, 1), ::testing::A<const Message&>())).Times(1);
    
    worker->on_retransmit(RetransmitMessage(1, std::move(missing_entries)));
    EXPECT_EQ(TestAccessor::get_log(worker.get()).latest_log_index(), 1u);
}

// Test: Worker triggers broker().reset() when leader is missing from the broker_map
TEST_F(WorkerStateTest, WorkerResetsOnMapDesync) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    // Note: Empty map, leader 1 is NOT present
    auto worker = std::make_shared<WorkerState>(std::move(*init_state), 1, 1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(worker));

    EXPECT_CALL(mock, reset()).Times(1);
    
    worker->on_logappend(LogAppendMessage(1, 1, 1, {}));
}

}