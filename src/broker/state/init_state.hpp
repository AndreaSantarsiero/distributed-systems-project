#ifndef BROKER_INIT_STATE_H
#define BROKER_INIT_STATE_H

#include "broker/state/broker_state.hpp"
#include "common/protocol/broker_message.hpp"

#include <boost/asio/steady_timer.hpp>
#include <deque>

namespace chat::broker {

class InitBrokerState final : public BrokerState {
    public:
        InitBrokerState(IBroker& broker);
        InitBrokerState(InitBrokerState&& other) = default;
        InitBrokerState(const InitBrokerState& other) = delete;
        InitBrokerState &operator=(const InitBrokerState& other) = delete;
        InitBrokerState &operator=(InitBrokerState&& other) = delete;
        ~InitBrokerState() override;
        // -- Logger Utils
        constexpr std::string name() const override { return "INIT"; }
        // -- Discovery
        void restart_timers() override;
        void stop_timers() override;
        void on_discovery(const DiscoveryMessage& msg) override;
        void on_map(const BrokerMapMessage& msg) override;
        void on_leave(const BrokerLeaveMessage& msg) override;
        void on_endquiescence(const EndQuiescenceMessage& msg) override;
        // -- Dropped
        void on_sendreq(const SendReqMessage& msg) override;
        void on_requestvote(const RequestVoteMessage& msg) override;
        void on_voteack(const VoteAckMessage& msg) override;
        void on_logappend(const LogAppendMessage& msg) override;
        void on_logack(const LogAckMessage& msg) override;
        void on_electionkeepalive(const ElectionKeepAliveMessage& msg) override;
        void on_logcommit(const LogCommitMessage& msg) override;
        void on_retransmitreq(const RetransmitRequestMessage& msg) override;
        void on_retransmit(const RetransmitMessage& msg) override;
        // - Client Handling
        void on_clientsendreq(const ClientSendRequestMessage& msg) override;
    private:
        void become_leader();
        void start_discovery_broadcast();
        void reset_expiration_timer();
        void on_discovery_expired();

        std::unordered_map<uint64_t, std::deque<ClientSendRequestMessage>> client_requests_;

        boost::asio::steady_timer discovery_timer_;
        boost::asio::steady_timer expire_timer_;
};

} //namespace chat::broker

#endif