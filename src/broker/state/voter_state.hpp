#ifndef BROKER_STATE_VOTER_H
#define BROKER_STATE_VOTER_H

#include "broker_state.hpp"
#include "protocol/broker_message.hpp"

#include <boost/asio/steady_timer.hpp>

namespace chat::broker {

class VoterState : public BrokerState {
    public:
        static constexpr auto ELECTION_TIMEOUT_MIN = std::chrono::milliseconds(200);
        static constexpr auto ELECTION_TIMEOUT_MAX = std::chrono::milliseconds(370);

        VoterState(BrokerState&& base, uint64_t voted, uint64_t term, uint64_t voted_epoch, uint64_t voted_index);
        VoterState(const VoterState& other) = delete;
        VoterState &operator=(const VoterState& other) = delete;
        ~VoterState() override;

        void on_logappend(const LogAppendMessage& msg) override;
        void on_logcommit(const LogCommitMessage& msg) override;
        void on_retransmit(const RetransmitMessage& msg) override;
        void on_newmessage(const NewChatMessage& msg) override;
        void on_requestvote(const RequestVoteMessage& msg) override;
        /**
         * @brief Handling of this message is to be dropped during this state.
         */
        void on_voteack(const VoteAckMessage& msg) override;
        /**
         * @brief Handling of this message is to be dropped during this state.
         */
        void on_retransmitreq(const RetransmitRequestMessage& msg) override;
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
        /**
         * @brief Handling of this message is to be dropped during this state.
         */
        void on_mapack(const MapAckMessage& msg) override;
        /**
         * @brief Handling of this message is to be dropped during this state.
         */
        void on_map(const BrokerMapMessage& msg) override;

    private:
        void reset_election_timer();
        void on_election_timeout();
        void step_down_to_worker(uint64_t epoch);

        std::deque<NewChatMessage> queue_;
        uint64_t voted_;
        uint64_t term_;
        uint64_t voted_epoch_;
        uint64_t voted_index_;
        boost::asio::steady_timer election_timer_;
};

} //namespace chat::broker

#endif //BROKER_STATE_VOTER_H