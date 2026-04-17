#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "broker/state/mock_broker.hpp"
#include "state/init_state.hpp"
#include "state/voter_state.hpp"
#include "state/worker_state.hpp"
#include "config/broker_config.hpp"

using namespace chat::broker;
using namespace chat::broker::test;
using ::testing::_;
using ::testing::Invoke;
using ::testing::ReturnRef;
using ::testing::Return;
using ::testing::AnyNumber;

class TestAccessor : public BrokerState {
public:
    static BrokerMap& get_map(BrokerState* state) {
        return static_cast<TestAccessor*>(state)->broker_map();
    }
};

class VoterStateTest : public ::testing::Test {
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

// Test: a VoterState correctly answers to a valid RequestVoteMessage with a VoteAckMessage
TEST_F(VoterStateTest, VotesForValidCandidate) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, BrokerDescriptor(3, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(5, BrokerDescriptor(5, "127.0.0.1", 8082));

    // We start as a voter that already voted for candidate 2 in term 1
    auto voter = std::make_unique<VoterState>(
        std::move(*init_state), /*voted=*/2, /*term=*/1, /*voted_epoch=*/0, /*voted_index=*/0, std::deque<NewChatMessage>()
    );

    // Another candidate (uuid 3) asks for a vote for a NEWER term (term 2)
    // The voter should accept it, update its state, and send a VoteAckMessage + RetransmitRequestMessage
    EXPECT_CALL(mock, send_to(_, _)).Times(2);

    auto req = RequestVoteMessage(3, 2, 0, 0);
    voter->on_requestvote(req);
    
    // It shouldn't transition yet, just vote
    EXPECT_CALL(mock, transition(_)).Times(0);
}

// Test: a VoterState correctly transitions to WorkerState when it receives a LogAppend from a Leader
TEST_F(VoterStateTest, TransitionsToWorkerOnLeaderHeartbeat) {
    EXPECT_CALL(mock, ctx()).WillRepeatedly(ReturnRef(ctx));
    EXPECT_CALL(mock, uuid()).WillRepeatedly(Return(5));
    EXPECT_CALL(mock, send_broadcast(_)).Times(AnyNumber());
    
    auto init_state = std::make_unique<InitBrokerState>(mock);
    TestAccessor::get_map(init_state.get()).add(2, BrokerDescriptor(2, "127.0.0.1", 8080));
    TestAccessor::get_map(init_state.get()).add(3, BrokerDescriptor(3, "127.0.0.1", 8081));
    TestAccessor::get_map(init_state.get()).add(5, BrokerDescriptor(5, "127.0.0.1", 8082));

    auto voter = std::make_unique<VoterState>(
        std::move(*init_state), /*voted=*/2, /*term=*/1, /*voted_epoch=*/0, /*voted_index=*/0, std::deque<NewChatMessage>()
    );

    // It should transition to WorkerState
    EXPECT_CALL(mock, transition(_)).WillOnce(Invoke([](std::unique_ptr<BrokerState> new_state) {
        auto* worker = dynamic_cast<WorkerState*>(new_state.get());
        EXPECT_NE(worker, nullptr) << "Expected transition to WorkerState";
    }));

    EXPECT_CALL(mock, send_to(_, _))
        .WillRepeatedly(Invoke([](BrokerDescriptor, const BrokerMessage& msg) {
            EXPECT_EQ(dynamic_cast<const LogAppendMessage*>(&msg), nullptr) 
                << "VoterState erroneously forwarded the LogAppendMessage back to the leader!";
        }));

    auto heartbeat = LogAppendMessage(2, 2, {});
    voter->on_logappend(heartbeat);
}
