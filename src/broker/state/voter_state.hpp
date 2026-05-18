#ifndef BROKER_STATE_VOTER_H
#define BROKER_STATE_VOTER_H

#include "broker/state/broker_state.hpp"
#include "common/protocol/broker_message.hpp"

#include <boost/asio/steady_timer.hpp>

namespace chat::broker {

class VoterState : public BrokerState {
    public:
        VoterState(BrokerState&& base, uint64_t voted, uint64_t term, uint64_t voted_starting, uint64_t voted_index);
        VoterState(const VoterState& other) = delete;
        VoterState &operator=(const VoterState& other) = delete;
        ~VoterState() override;
        constexpr std::string name() const override { return "VOTER"; }
        // -- Normal Operation
        void restart_timers() override;
        void stop_timers() override;
        void on_logappend(const LogAppendMessage& msg) override;
        void on_logcommit(const LogCommitMessage& msg) override;
        void on_retransmit(const RetransmitMessage& msg) override;
        void on_requestvote(const RequestVoteMessage& msg) override;
        // -- Dropped messages
        void on_sendreq(const SendReqMessage& msg) override;
        void on_voteack(const VoteAckMessage& msg) override;
        void on_electionkeepalive(const ElectionKeepAliveMessage& msg) override;
        void on_retransmitreq(const RetransmitRequestMessage& msg) override;
        void on_logack(const LogAckMessage& msg) override;
        void on_leave(const BrokerLeaveMessage& msg) override;
        void on_discovery(const DiscoveryMessage& msg) override;
        void on_endquiescence(const EndQuiescenceMessage& msg) override;
        void on_map(const BrokerMapMessage& msg) override;
        // -- Client Handling
        void on_clientsendreq(const ClientSendRequestMessage& msg) override;
    private:
        bool is_better(uint64_t log_index, uint64_t their_index, uint64_t uuid);
        void keepalive_timer_cb();
        void reset_election_timer();
        void on_election_timeout();

        uint64_t voted_;
        uint64_t term_;
        uint64_t voted_starting_;
        uint64_t voted_index_;
        
        boost::asio::steady_timer ka_timer_;
        boost::asio::steady_timer election_timer_;
};

} //namespace chat::broker

#endif //BROKER_STATE_VOTER_H