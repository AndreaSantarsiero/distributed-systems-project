#ifndef BROKER_STATE_VOTER_H
#define BROKER_STATE_VOTER_H

#include "broker/state/broker_state.hpp"
#include "broker/protocol/broker_message.hpp"

#include <boost/asio/steady_timer.hpp>
#include <deque>

namespace chat::broker {

class VoterState : public BrokerState {
    public:
        VoterState(BrokerState&& base, uint64_t voted, uint64_t term, uint64_t voted_epoch, uint64_t voted_index, std::deque<NewChatMessage> to_send);
        VoterState(const VoterState& other) = delete;
        VoterState &operator=(const VoterState& other) = delete;
        ~VoterState() override;

        constexpr std::string name() const override { return "VOTER"; }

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

        std::deque<NewChatMessage> queue_;
        uint64_t voted_;
        uint64_t term_;
        uint64_t voted_epoch_;
        uint64_t voted_index_;
        
        boost::asio::steady_timer election_timer_;
};

} //namespace chat::broker

#endif //BROKER_STATE_VOTER_H