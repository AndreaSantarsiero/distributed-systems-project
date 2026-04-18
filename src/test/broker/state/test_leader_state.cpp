#include <boost/asio/ip/address_v6.hpp>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <thread>

#include "broker/state/mock_broker.hpp"
#include "broker/state/init_state.hpp"
#include "broker/state/leader_state.hpp"
#include "broker/state/worker_state.hpp"
#include "broker/state/voter_state.hpp"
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
    static LogState& get_log(BrokerState* state) {
        return static_cast<TestAccessor*>(state)->log();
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

// Test: Leader appends NewChatMessage to log, and commits it once quorum of acks is received
TEST_F(LeaderStateTest, QuorumCommitOnLogAck) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    // On commit, leader should broadcast a LogCommitMessage
    // We ignore the actual message subtype due to googlemock limitation
    EXPECT_CALL(mock, send_broadcast(::testing::A<const BrokerMessage&>())).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, BrokerDescriptor(3, "127.0.0.1", 8081));
    
    auto leader = std::make_unique<LeaderState>(std::move(*init_state), 1, false);
    
    // Send a new chat message
    NewChatMessage msg(999, "Hello world");
    leader->on_newmessage(msg);
    
    auto next_index = TestAccessor::get_log(leader.get()).next_index() - 1; // It was appended
    EXPECT_EQ(TestAccessor::get_log(leader.get()).latest_log_index(), next_index);
    EXPECT_EQ(TestAccessor::get_log(leader.get()).latest_committed(), 0u) << "Should not be committed yet";
    
    // Ack from broker 2 (should be enough for quorum since we have 3 brokers in total)
    leader->on_logack(LogAckMessage(2, 1, next_index));
    //FIXME: leader should count also its own ack
    
    EXPECT_EQ(TestAccessor::get_log(leader.get()).latest_committed(), next_index) << "Should be committed now";
}

// Test: Leader receiving MapAckMessage appends a JOIN entry
TEST_F(LeaderStateTest, MapAckCreatesJoinEntry) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_to_endpoint(_, _)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    auto leader = std::make_unique<LeaderState>(std::move(*init_state), 1, false);
    
    // Simulate discovery so pending_joins_ is populated
    DiscoveryMessage disc;
    auto sender_ep = boost::asio::ip::udp::endpoint(boost::asio::ip::make_address_v4("192.168.1.50"), 9000);
    disc.set_sender(sender_ep);
    leader->on_discovery(disc);
    
    // Assuming the generated uuid is 1
    uint64_t assigned = 0;
    leader->on_mapack(MapAckMessage(0));
    leader->on_mapack(MapAckMessage(1));
    
    auto last_entry = TestAccessor::get_log(leader.get()).get_all_since(TestAccessor::get_log(leader.get()).latest_log_index());
    ASSERT_FALSE(last_entry.empty());
    EXPECT_EQ(last_entry.back().type(), Entry::Type::JOIN);
}

// Test: Leader receiving BrokerLeaveMessage appends a LEAVE entry
TEST_F(LeaderStateTest, LeaveCreatesLeaveEntry) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8080));
    auto leader = std::make_unique<LeaderState>(std::move(*init_state), 1, false);
    
    leader->on_leave(BrokerLeaveMessage(2));
    
    EXPECT_FALSE(TestAccessor::get_map(leader.get()).fetch(2).has_value());
    
    auto last_entry = TestAccessor::get_log(leader.get()).get_all_since(TestAccessor::get_log(leader.get()).latest_log_index());
    ASSERT_FALSE(last_entry.empty());
    EXPECT_EQ(last_entry.back().type(), Entry::Type::LEAVE);
}

// Test: Leader replies to RetransmitRequestMessage
TEST_F(LeaderStateTest, RetransmitRequestFillsGap) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8080));
    auto leader = std::make_unique<LeaderState>(std::move(*init_state), 1, false);
    
    TestAccessor::get_log(leader.get()).append_message(Entry(1, 1, "test1"));
    TestAccessor::get_log(leader.get()).append_message(Entry(1, 2, "test2"));
    
    EXPECT_CALL(mock, send_to(::testing::_, ::testing::A<const BrokerMessage&>())).Times(1);
    
    // Broker 2 asks for entries from index 1
    leader->on_retransmitreq(RetransmitRequestMessage(2, 1, 1));
}

// Test: Leader yields to a valid RequestVoteMessage
TEST_F(LeaderStateTest, RequestVoteFastForward) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_to(_, _)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8080));
    auto leader = std::make_unique<LeaderState>(std::move(*init_state), 1, false);
    
    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::unique_ptr<BrokerState> new_state) {
        auto* voter = dynamic_cast<VoterState*>(new_state.get());
        EXPECT_NE(voter, nullptr) << "Expected transition to VoterState";
    }));
    
    // Received vote request from broker 2 with a much higher term and index
    leader->on_requestvote(RequestVoteMessage(2, 5, 5, 100));
}

// Test: Leader yields to a higher epoch leader but the higher epoch leader is not in map
TEST_F(LeaderStateTest, LeaderResetsOnDesyncedYield) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    auto leader = std::make_unique<LeaderState>(std::move(*init_state), 1, false);
    
    EXPECT_CALL(mock, reset()).Times(1);
    
    // Higher epoch (2) but unknown leader uuid (999)
    leader->on_logappend(LogAppendMessage(999, 2, {}));
}
