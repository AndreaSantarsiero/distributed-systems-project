#pragma once

#include "state/broker_state.hpp"

#include <boost/asio/deadline_timer.hpp>

namespace chat::broker::state {

using namespace msg;

class InitBrokerState final : public BrokerState {
    public:
        InitBrokerState(Broker& broker);
        InitBrokerState(InitBrokerState&& other) = default;
        InitBrokerState(const InitBrokerState& other) = delete;
        InitBrokerState &operator=(const InitBrokerState& other) = delete;
        InitBrokerState &operator=(InitBrokerState&& other) = delete;
        void on_requestvote(const RequestVoteMessage& msg) override;
        void on_logappend(const LogAppendMessage& msg) override;
        void on_logack(const LogAckMessage& msg) override;
        void on_logcommit(const LogCommitMessage& msg) override;
        void on_newmessage(const NewChatMessage& msg) override;
        ~InitBrokerState() override;
    private:
        void timer_reset();
        void be_leader();
        boost::asio::deadline_timer timeout_timer_;
};

}