#include <boost/asio/ip/address_v4.hpp>
#include <boost/asio/ip/address_v6.hpp>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <vector>

#include "broker/state/mock_broker.hpp"
#include "broker/state/init_state.hpp"
#include "broker/state/leader_state.hpp"
#include "broker/state/worker_state.hpp"
#include "broker/state/voter_state.hpp"
#include "broker/config/broker_config.hpp"
#include "common/log/entry.hpp"
#include "common/protocol/broker_message.hpp"

using namespace chat::broker;
using namespace chat::broker::test;
using ::testing::_;
using ::testing::Invoke;
using ::testing::ReturnRef;
using ::testing::Return;
using ::testing::AnyNumber;

namespace chat::broker {

class TestAccessor : public BrokerState {
public:
    static BrokerMap& get_map(BrokerState* state) {
        return static_cast<TestAccessor*>(state)->broker_map();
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

class LeaderStateTest : public ::testing::Test {
protected:
    void SetUp() override {
        BrokerConfig::get_mut()._set_worker_liveness_timeout(std::chrono::milliseconds(50));
        BrokerConfig::get_mut()._set_append_t(std::chrono::milliseconds(30));
        BrokerConfig::get_mut()._set_min_brokers(3);
        // Init timers set high so they don't interfere when constructing InitState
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
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, send_to(_,_)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8081));
    
    // Expect transition to WorkerState
    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::shared_ptr<BrokerState> new_state) {
        auto* worker = dynamic_cast<WorkerState*>(new_state.get());
        EXPECT_NE(worker, nullptr) << "Expected transition to WorkerState";
    }));

    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 1);
    
    // Simulate incoming logappend from a different leader (uuid=2) at a higher epoch (epoch=2)
    auto msg = LogAppendMessage(2, 2, 3, {});
    msg.set_sender(ba::ip::udp::endpoint(ba::ip::make_address_v4("127.0.0.1"), 8081));
    leader->on_logappend(msg);
}

// Test: leader ignores LogAppend from itself (prevents self-yield)
TEST_F(LeaderStateTest, IgnoresOwnLogAppend) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 1);
    
    // No transition should happen when receiving our own LogAppend
    EXPECT_CALL(mock, transition(_)).Times(0);
    
    auto msg = LogAppendMessage(1, 1, 3, {});
    leader->on_logappend(msg);
}

// Test: leader responds to discovery messages by sending a BrokerMapMessage
// to the sender's endpoint with an assigned UUID
TEST_F(LeaderStateTest, RespondsToDiscoveryWithMap) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::make_quiescence(init_state.get());
    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 1); // quiescent
    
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
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 5);
    
    // No transition for a stale message from epoch 3 (lower than epoch 5)
    EXPECT_CALL(mock, reset()).Times(1);
    
    auto msg = LogAppendMessage(2, 3, 3, {});
    leader->on_logappend(msg);
}

// Test: leader checks liveness of workers and removes them if they time out
TEST_F(LeaderStateTest, HandlesWorkerLivenessTimeout) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    
    // Setup a cluster with 3 brokers: 1 (leader), 2, 3
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, NetDescriptor(3, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8082));

    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(leader));
    leader->restart_timers();
    // Wait 30ms -> no one times out yet since timeout is 50ms
    ctx.run_for(std::chrono::milliseconds(30));

    // Broker 3 sends an ack to reset its liveness timer
    auto ack3 = LogAckMessage(3, 0, 1, 0);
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
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    // On commit, leader should broadcast a LogCommitMessage
    // We ignore the actual message subtype due to googlemock limitation
    EXPECT_CALL(mock, send_broadcast(::testing::A<const BrokerMessage&>())).Times(AnyNumber());
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, NetDescriptor(3, "127.0.0.1", 8081));
    TestAccessor::make_nonquiescence(init_state.get());
    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 1);
    auto quiescent = TestAccessor::get_quiescent(leader.get());
    EXPECT_EQ(quiescent, false);
    // Send a new chat message
    SendReqMessage msg(999, 5, 4, ChatMessage("Hello world", 1, 2));
    leader->on_sendreq(msg);
    
    EXPECT_EQ(TestAccessor::get_log(leader.get()).latest_log_index(), 1u);
    EXPECT_EQ(TestAccessor::get_log(leader.get()).latest_committed(), 0u) << "Should not be committed yet";
    // Ack from broker 2 (should be enough for quorum since we have 3 brokers in total)
    leader->on_logack(LogAckMessage(2, 1, 1, 1));
    
    EXPECT_EQ(TestAccessor::get_log(leader.get()).latest_committed(), 1u) << "Should be committed now";
}

// Test: Leader receiving MapAckMessage appends a JOIN entry
TEST_F(LeaderStateTest, DiscoveryCreatesJoinEntry) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_to_endpoint(_, _)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 1);

    // Capture the UUID that will be assigned before on_discovery generates it
    uint64_t assigned = TestAccessor::get_map(leader.get()).next_uuid();

    // Simulate discovery so pending_joins_ is populated
    DiscoveryMessage disc;
    auto sender_ep = boost::asio::ip::udp::endpoint(boost::asio::ip::make_address_v4("192.168.1.50"), 9000);
    disc.set_sender(sender_ep);
    leader->on_discovery(disc);
    
    auto last_entry = TestAccessor::get_log(leader.get()).get_all_since(TestAccessor::get_log(leader.get()).latest_log_index());
    ASSERT_FALSE(last_entry.empty());
    EXPECT_EQ(last_entry.back().type(), Entry::Type::JOIN);
    ASSERT_TRUE(TestAccessor::get_map(leader.get()).entries().contains(assigned));
}

// Test: Leader receiving BrokerLeaveMessage appends a LEAVE entry
TEST_F(LeaderStateTest, LeaveCreatesLeaveEntry) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 1);
    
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
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));

    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 1);
    
    TestAccessor::get_log(leader.get()).append_message(Entry(1, 1, 0, 0, ChatMessage("test1", 0 ,1)));
    TestAccessor::get_log(leader.get()).append_message(Entry(1, 2, 0, 0, ChatMessage("test2", 0 ,1)));
    
    EXPECT_CALL(mock, send_to(::testing::_, ::testing::A<const Message&>())).Times(1);
    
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
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 1);
    
    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::shared_ptr<BrokerState> new_state) {
        auto* voter = dynamic_cast<VoterState*>(new_state.get());
        EXPECT_NE(voter, nullptr) << "Expected transition to VoterState";
    }));
    
    // Received vote request from broker 2 with a much higher term and index
    leader->on_requestvote(RequestVoteMessage(2, 5, 6, 100));
}

// Test: Leader yields to a higher epoch leader but the higher epoch leader is not in map
TEST_F(LeaderStateTest, LeaderResetsOnDesyncedYield) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 1);
    
    EXPECT_CALL(mock, reset()).Times(1);
    
    // Higher epoch (2) but unknown leader uuid (999)
    leader->on_logappend(LogAppendMessage(999, 2, 2, {}));
}

TEST_F(LeaderStateTest, LeaderResetsOnPartition) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(1));
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_to(_, _)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(1, NetDescriptor(1, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(3, NetDescriptor(3, "127.0.0.1", 8082));
    TestAccessor::get_map(init_state.get()).add(4, NetDescriptor(4, "127.0.0.1", 8083));

    auto leader = std::make_shared<LeaderState>(std::move(*init_state), 1);

    EXPECT_CALL(mock, reset()).Times(1);

    auto msg = LogAppendMessage(1, 3, 14, std::vector<Entry>());
    auto addr = boost::asio::ip::make_address_v4("127.0.0.1");
    msg.set_sender(boost::asio::ip::udp::endpoint(addr, 8085));
    msg.get_handled(*leader);
}

}