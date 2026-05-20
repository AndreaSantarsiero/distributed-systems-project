#include "gmock/gmock.h"
#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "broker/state/mock_broker.hpp"
#include "broker/state/init_state.hpp"
#include "broker/state/voter_state.hpp"
#include "broker/state/worker_state.hpp"
#include "broker/state/candidate_state.hpp"
#include "broker/config/broker_config.hpp"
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

class VoterStateTest : public ::testing::Test {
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

// Test: a VoterState correctly answers to a valid RequestVoteMessage with a VoteAckMessage
TEST_F(VoterStateTest, VotesForValidCandidate) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));

    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, NetDescriptor(3, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    // We start as a voter that already voted for candidate 2 in term 1
    auto voter = std::make_shared<VoterState>(
        std::move(*init_state), /*voted=*/2, /*term=*/1, /*voted_starting*/ 10, /*voted_index=*/0
    );
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(voter));

    // Another candidate (uuid 3) asks for a vote for a NEWER term (term 2)
    // The voter should accept it, update its state, and send a VoteAckMessage + RetransmitRequestMessage
    EXPECT_CALL(mock, send_to(_, _)).Times(2);

    auto req = RequestVoteMessage(3, 2, 4, 0);
    voter->on_requestvote(req);
    
    // It shouldn't transition yet, just vote
    EXPECT_CALL(mock, transition(_)).Times(0);
}

// Test: a VoterState correctly transitions to WorkerState when it receives a LogAppend from a Leader
TEST_F(VoterStateTest, TransitionsToWorkerOnLeaderHeartbeat) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));

    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, NetDescriptor(3, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto voter = std::make_shared<VoterState>(
        std::move(*init_state), /*voted=*/2, /*term=*/1, /*voted_starting*/ 10, /*voted_index=*/0
    );
 
    // It should transition to WorkerState
    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::shared_ptr<BrokerState> new_state) {
        auto* worker = dynamic_cast<WorkerState*>(new_state.get());
        EXPECT_NE(worker, nullptr) << "Expected transition to WorkerState";
    }));
    
    auto heartbeat = LogAppendMessage(2, 2, 3, {});
    voter->on_logappend(heartbeat);
}

// Test: a VoterState becomes CandidateState if the election timeout fires
TEST_F(VoterStateTest, TransitionsToCandidateOnTimeout) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));

    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto voter = std::make_shared<VoterState>(
        std::move(*init_state), /*voted=*/2, /*term=*/1, /*voted_starting*/ 10, /*voted_index=*/0
    );
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(voter));
    voter->restart_timers();

    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::shared_ptr<BrokerState> new_state) {
        auto* candidate = dynamic_cast<CandidateState*>(new_state.get());
        EXPECT_NE(candidate, nullptr) << "Expected transition to CandidateState";
    }));
    
    // Wait for the timeout to fire (80-100ms)
    ctx.run_for(std::chrono::milliseconds(200));
}

// Test: a VoterState ignores RequestVote from a stale term
TEST_F(VoterStateTest, IgnoresStaleRequestVote) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));

    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto voter = std::make_shared<VoterState>(
        std::move(*init_state), /*voted=*/2, /*term=*/3, /*voted_starting*/ 10, /*voted_index=*/0
    );
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(voter));

    // Should not send anything back
    EXPECT_CALL(mock, send_to(_, _)).Times(0);
    EXPECT_CALL(mock, transition(_)).Times(0);

    auto req = RequestVoteMessage(2, 2, 3, 0); // Term 2 is stale
    voter->on_requestvote(req);
}

// Test: a VoterState yields to a LogCommitMessage
TEST_F(VoterStateTest, YieldsToLogCommit) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, send_to(_, _)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));

    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto voter = std::make_shared<VoterState>(
        std::move(*init_state), /*voted=*/2, /*term=*/1, /*voted_starting*/ 10, /*voted_index=*/0
    );
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(voter));

    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::shared_ptr<BrokerState> new_state) {
        auto* worker = dynamic_cast<WorkerState*>(new_state.get());
        EXPECT_NE(worker, nullptr) << "Expected transition to WorkerState";
    }));
    
    auto msg = LogCommitMessage(2, 2, 10);
    voter->on_logcommit(msg);
}

// Test: a VoterState queues NewChatMessage and forwards it on yield
TEST_F(VoterStateTest, QueuesAndForwardsMessagesOnYield) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));

    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto voter = std::make_shared<VoterState>(
        std::move(*init_state), /*voted=*/2, /*term=*/1, /*voted_starting*/ 10, /*voted_index=*/0
    );
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(voter));

    voter->on_sendreq(SendReqMessage(55, 0, 0, ChatMessage("queued message", 0, 1)));

    EXPECT_CALL(mock, transition(_)).Times(1);

    voter->on_logappend(LogAppendMessage(2, 2, 3, {}));
}

// Test: Voter appends retransmitted entries to log
TEST_F(VoterStateTest, VoterAppendsRetransmittedEntries) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));

    auto init_state = std::make_shared<InitState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, NetDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(5, NetDescriptor(5, "127.0.0.1", 8082));

    auto voter = std::make_shared<VoterState>(
        std::move(*init_state), /*voted=*/2, /*term=*/1, /*voted_starting*/ 10, /*voted_index=*/0
    );
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(voter));
    TestAccessor::get_log(voter.get()).new_epoch(1);
    
    std::vector<Entry> missing_entries;
    missing_entries.emplace_back(1, 1, 0, 0, ChatMessage("msg1", 0, 1));
    
    voter->on_retransmit(RetransmitMessage(1, std::move(missing_entries)));
    EXPECT_EQ(TestAccessor::get_log(voter.get()).latest_log_index(), 1u);
}

// Test: Voter triggers broker().reset() when leader is missing from the broker_map
TEST_F(VoterStateTest, VoterResetsOnMapDesync) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    EXPECT_CALL(mock, endpoint()).Times(AnyNumber()); 
    EXPECT_CALL(mock, seq()).WillRepeatedly(Return(1));
    
    auto init_state = std::make_shared<InitState>(mock);
    auto voter = std::make_shared<VoterState>(
        std::move(*init_state), /*voted=*/2, /*term=*/1, /*voted_starting*/ 10, /*voted_index=*/0
    );
    EXPECT_CALL(mock, get_state_handle).WillRepeatedly(Return(voter));
    
    EXPECT_CALL(mock, reset()).Times(1);
    
    voter->on_logappend(LogAppendMessage(999, 1, 3, {}));
}

}