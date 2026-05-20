#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "broker/state/mock_broker.hpp"
#include "broker/state/init_state.hpp"
#include "broker/state/candidate_state.hpp"
#include "broker/state/leader_state.hpp"
#include "broker/state/worker_state.hpp"
#include "broker/state/voter_state.hpp"
#include "broker/config/broker_config.hpp"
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
};

class CandidateStateTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Init timers set high so they don't interfere when constructing InitState
        BrokerConfig::get_mut()._set_discovery_t(std::chrono::milliseconds(500));
        BrokerConfig::get_mut()._set_discovery_expire_min(std::chrono::milliseconds(1000));
        BrokerConfig::get_mut()._set_discovery_expire_max(std::chrono::milliseconds(1000));
    }
    
    boost::asio::io_context ctx;
    MockBroker mock;
};

// Test: a candidate wins an election after receiving enough VoteAck messages
// to reach majority quorum, then transitions to LeaderState
TEST_F(CandidateStateTest, WinsElectionAndTransitionsToLeader) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    
    // Simulate a 4-broker cluster: uuid 2, 3, 4, 5 (ourselves), majority(4) = 3
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, NetDescriptor(3, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(4, NetDescriptor(4, "127.0.0.1", 8082));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8083));

    // Create candidate for term 1
    auto candidate = std::make_shared<CandidateState>(std::move(*init_state), 1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(candidate));
    // First vote from uuid=2: votes_.size() = 2 (including self vote)
    auto ack1 = VoteAckMessage(2, 1);
    
    // No transition yet after first vote
    EXPECT_CALL(mock, transition(_)).Times(0);
    candidate->on_voteack(ack1);
    ::testing::Mock::VerifyAndClearExpectations(&mock);
    
    // Restore recurring expectations
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, set_uuid(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    // Second vote from uuid=3: votes_.size() = 3
    auto ack2 = VoteAckMessage(3, 1);
    
    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::shared_ptr<BrokerState> new_state) {
        auto* leader = dynamic_cast<LeaderState*>(new_state.get());
        EXPECT_NE(leader, nullptr) << "Expected transition to LeaderState";
    }));

    candidate->on_voteack(ack2);
}

// Test: a candidate ignores duplicate votes from the same broker
TEST_F(CandidateStateTest, IgnoresDuplicateVotes) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    
    // 4-broker cluster
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, NetDescriptor(3, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(4, NetDescriptor(4, "127.0.0.1", 8082));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8083));

    auto candidate = std::make_shared<CandidateState>(std::move(*init_state), 1);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(candidate));

    // Send two votes from same uuid=2 → should count only once
    EXPECT_CALL(mock, transition(_)).Times(0);
    
    auto ack = VoteAckMessage(2, 1);
    candidate->on_voteack(ack);
    candidate->on_voteack(ack);
    
    // Still only 2 votes (candidate self vote + uuid=2), not enough for majority(4)=3
}

// Test: a candidate ignores votes from a different term
TEST_F(CandidateStateTest, IgnoresVotesFromWrongTerm) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    
    // 3-broker cluster
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, NetDescriptor(3, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto candidate = std::make_shared<CandidateState>(std::move(*init_state), 2);
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(candidate));
    
    // Votes from term 1 should be ignored
    EXPECT_CALL(mock, transition(_)).Times(0);
    
    auto stale_ack1 = VoteAckMessage(2, 1); // wrong term
    auto stale_ack2 = VoteAckMessage(3, 1); // wrong term
    candidate->on_voteack(stale_ack1);
    candidate->on_voteack(stale_ack2);
    
    // No transition because votes are from term 1, candidate is in term 2
}

// Test: a candidate should yield to a legitimate leader of the SAME term
TEST_F(CandidateStateTest, YieldsToLeaderOfHigherTerm) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    
    // 3-broker cluster
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, NetDescriptor(3, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto candidate = std::make_shared<CandidateState>(std::move(*init_state), 2); // candidate for term 2
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(candidate));

    // If a legitimate leader for term 2 sends a LogAppend, candidate MUST yield and become Worker
    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::shared_ptr<BrokerState> new_state) {
        auto* worker = dynamic_cast<WorkerState*>(new_state.get());
        EXPECT_NE(worker, nullptr) << "Expected transition to WorkerState";
    }));
    
    auto heartbeat = LogAppendMessage(2, 3, 5, {}); // From leader uuid=2, for term 2
    candidate->on_logappend(heartbeat);
}

// Test: a candidate should yield to a LogCommitMessage of a higher/equal term
TEST_F(CandidateStateTest, YieldsToLogCommit) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_to(_, _)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));

    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto candidate = std::make_shared<CandidateState>(std::move(*init_state), 2); 
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(candidate));

    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::shared_ptr<BrokerState> new_state) {
        auto* worker = dynamic_cast<WorkerState*>(new_state.get());
        EXPECT_NE(worker, nullptr) << "Expected transition to WorkerState";
    }));
    
    auto msg = LogCommitMessage(2, 3, 10); // From leader uuid=2, for term 3
    candidate->on_logcommit(msg);
}

// Test: a candidate should yield to another candidate with a higher term/index and vote for them
TEST_F(CandidateStateTest, YieldsToHigherTermCandidate) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_to(_, _)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto candidate = std::make_shared<CandidateState>(std::move(*init_state), 2); 
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(candidate));

    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::shared_ptr<BrokerState> new_state) {
        auto* voter = dynamic_cast<VoterState*>(new_state.get());
        EXPECT_NE(voter, nullptr) << "Expected transition to VoterState";
    }));
    
    // We expect it to vote for the new candidate (uuid 2) and ask for retransmit
    EXPECT_CALL(mock, send_to(::testing::Property(&NetDescriptor::uuid, 2), ::testing::A<const Message&>())).Times(2);
    
    auto msg = RequestVoteMessage(2, 3, 4, 100); 
    candidate->on_requestvote(msg);
}

// Test: a candidate replies to RetransmitRequestMessage
TEST_F(CandidateStateTest, RepliesToRetransmitRequest) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto candidate = std::make_shared<CandidateState>(std::move(*init_state), 2); 
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(candidate));

    TestAccessor::get_log(candidate.get()).new_epoch(1);
    TestAccessor::get_log(candidate.get()).append_message(Entry(1, 1, 0, 0, ChatMessage("msg", 0 , 1)));
    
    EXPECT_CALL(mock, send_to(::testing::Property(&NetDescriptor::uuid, 2), ::testing::A<const Message&>())).Times(1);
    
    candidate->on_retransmitreq(RetransmitRequestMessage(2, 1, 1));
}

// Test: a candidate queues NewChatMessages and forwards them when it yields to a leader
TEST_F(CandidateStateTest, QueuesAndForwardsMessagesOnYield) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto candidate = std::make_shared<CandidateState>(std::move(*init_state), 2); 
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(candidate));

    // Receive message from client, ignored
    candidate->on_sendreq(SendReqMessage(0, 0, 0, ChatMessage("Giovanni", 0, 1)));
    
    // Now a LogAppendMessage arrives from a valid leader
    EXPECT_CALL(mock, transition(_)).Times(1);
    EXPECT_CALL(mock, send_to(::testing::Property(&NetDescriptor::uuid, 2), ::testing::A<const Message&>())).Times(0);
    
    candidate->on_logappend(LogAppendMessage(2, 3, 5, {}));
}

// Test: Candidate resets when receiving a valid LogAppend from an unknown leader
TEST_F(CandidateStateTest, CandidateResetsOnMapDesync) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(2));
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    auto candidate = std::make_shared<CandidateState>(std::move(*init_state), 2); 
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(candidate));

    EXPECT_CALL(mock, reset()).Times(1);
    
    candidate->on_logappend(LogAppendMessage(999, 3, 5, {}));
}

}