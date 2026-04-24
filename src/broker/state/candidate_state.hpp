#ifndef BROKER_STATE_CANDIDATE_H
#define BROKER_STATE_CANDIDATE_H

#include "broker/state/broker_state.hpp"
#include "common/protocol/broker_message.hpp"

#include <boost/asio/steady_timer.hpp>
#include <set>

#define MAX_TIMES 3

namespace chat::broker {

class CandidateState : public BrokerState {
    public:
        CandidateState(BrokerState&& base, uint64_t term);
        CandidateState(BrokerState&& base, uint64_t term, uint64_t times_reset);
        CandidateState(const CandidateState& other) = delete;
        CandidateState &operator=(const CandidateState& other) = delete;
        ~CandidateState() override;
        // -- Logger Utils
        constexpr std::string name() const override { return "CANDIDATE"; }
        // -- Normal Operation
        void on_logappend(const LogAppendMessage& msg) override;
        void on_logcommit(const LogCommitMessage& msg) override;
        void on_retransmitreq(const RetransmitRequestMessage& msg) override;
        void on_requestvote(const RequestVoteMessage& msg) override;
        void on_voteack(const VoteAckMessage& msg) override;
        // -- Dropped messages
        void on_sendreq(const SendReqMessage& msg) override;
        void on_retransmit(const RetransmitMessage& msg) override;
        void on_logack(const LogAckMessage& msg) override;
        void on_leave(const BrokerLeaveMessage& msg) override;
        void on_discovery(const DiscoveryMessage& msg) override;
        void on_endquiescence(const EndQuiescenceMessage& msg) override;
        void on_map(const BrokerMapMessage& msg) override;
        void on_mapack(const MapAckMessage& msg) override;
        // - Client Handling
        void on_clientsendreq(const ClientSendRequestMessage& msg) override;
    private:
        bool is_better(uint64_t log_index, uint64_t their_index, uint64_t uuid);
        void reset_election_timer();
        void on_election_timeout();

        std::set<uint64_t> votes_;
        uint64_t term_;
        uint64_t times_;

        boost::asio::steady_timer election_timer_;
};

} //namespace chat::broker

#endif //BROKER_STATE_CANDIDATE_H