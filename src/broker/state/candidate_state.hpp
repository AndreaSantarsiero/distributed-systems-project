#ifndef BROKER_STATE_CANDIDATE_H
#define BROKER_STATE_CANDIDATE_H

#include "broker_state.hpp"

#include <set>

namespace chat::broker {

class CandidateState : public BrokerState {
    public:
        CandidateState(BrokerState&& base, uint64_t term);
        CandidateState(const CandidateState& other) = delete;
        CandidateState &operator=(const CandidateState& other) = delete;
        ~CandidateState() override;

        std::string name() const override { return "CANDIDATE"; }

        void on_logappend(const LogAppendMessage& msg) override;
        void on_logcommit(const LogCommitMessage& msg) override;
        void on_retransmitreq(const RetransmitRequestMessage& msg) override;
        void on_newmessage(const NewChatMessage& msg) override;
        void on_requestvote(const RequestVoteMessage& msg) override;
        void on_voteack(const VoteAckMessage& msg) override;
        /**
         * @brief Handling of this message is to be dropped during this state.
         */
        void on_retransmit(const RetransmitMessage& msg) override;
        /**
         * @brief Handling of this message is to be dropped during this state.
         */
        void on_logack(const LogAckMessage& msg) override;
        /**
         * @brief Handling of this message is to be dropped during this state.
         */
        void on_join(const BrokerJoinMessage& msg) override;
        /**
         * @brief Handling of this message is to be dropped during this state.
         */
        void on_leave(const BrokerLeaveMessage& msg) override;
        /**
         * @brief Handling of this message is to be dropped during this state.
         */
        void on_discovery(const DiscoveryMessage& msg) override;
        /**
         * @brief Handling of this message is to be dropped during this state.
         */
        void on_endquiescence(const EndQuiescenceMessage& msg) override;
    private:
        std::set<uint64_t> votes_;
        std::deque<NewChatMessage> queue_;
        uint64_t term_;
};

} //namespace chat::broker

#endif //BROKER_STATE_CANDIDATE_H