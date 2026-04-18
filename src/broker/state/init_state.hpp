#ifndef BROKER_INIT_STATE_H
#define BROKER_INIT_STATE_H

#include "broker/state/broker_state.hpp"

#include <boost/asio/steady_timer.hpp>

namespace chat::broker {

class InitBrokerState final : public BrokerState {
    public:
        InitBrokerState(IBroker& broker);
        InitBrokerState(InitBrokerState&& other) = default;
        InitBrokerState(const InitBrokerState& other) = delete;
        InitBrokerState &operator=(const InitBrokerState& other) = delete;
        InitBrokerState &operator=(InitBrokerState&& other) = delete;
        ~InitBrokerState() override;

        constexpr std::string name() const override { return "INIT"; }

        // discovery flow messages
        void on_discovery(const DiscoveryMessage& msg) override;
        void on_map(const BrokerMapMessage& msg) override;
        void on_mapack(const MapAckMessage& msg) override;
        void on_leave(const BrokerLeaveMessage& msg) override;
        void on_endquiescence(const EndQuiescenceMessage& msg) override;

        // messages from active network
        void on_requestvote(const RequestVoteMessage& msg) override;
        void on_voteack(const VoteAckMessage& msg) override;
        void on_logappend(const LogAppendMessage& msg) override;
        void on_logack(const LogAckMessage& msg) override;
        void on_logcommit(const LogCommitMessage& msg) override;
        void on_retransmitreq(const RetransmitRequestMessage& msg) override;
        void on_retransmit(const RetransmitMessage& msg) override;
        void on_newmessage(const NewChatMessage& msg) override;

    private:
        void become_leader();
        void start_discovery_broadcast();
        void reset_expiration_timer();
        void on_discovery_expired();

        boost::asio::steady_timer discovery_timer_;
        boost::asio::steady_timer expire_timer_;
};

} //namespace chat::broker

#endif