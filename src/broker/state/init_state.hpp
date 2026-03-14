#ifndef BROKER_INIT_STATE_H
#define BROKER_INIT_STATE_H

#include "state/broker_state.hpp"

#include <boost/asio/steady_timer.hpp>
#include <chrono>

namespace chat::broker {

class InitBrokerState final : public BrokerState {
    public:
        static constexpr auto DISCOVERY_T = std::chrono::milliseconds(100);
        static constexpr auto DISCOVERY_EXPIRE_MIN = std::chrono::milliseconds(3000);
        static constexpr auto DISCOVERY_EXPIRE_MAX = std::chrono::milliseconds(5000);

        InitBrokerState(Broker& broker);
        InitBrokerState(InitBrokerState&& other) = default;
        InitBrokerState(const InitBrokerState& other) = delete;
        InitBrokerState &operator=(const InitBrokerState& other) = delete;
        InitBrokerState &operator=(InitBrokerState&& other) = delete;
        ~InitBrokerState() override;

        void on_discovery(const DiscoveryMessage& msg) override;
        void on_map(const BrokerMapMessage& msg) override;
        void on_join(const BrokerJoinMessage& msg) override;
        void on_endquiescence(const EndQuiescenceMessage& msg) override;

        void on_requestvote(const RequestVoteMessage& msg) override;
        void on_logappend(const LogAppendMessage& msg) override;

    private:
        void start_discovery_broadcast();
        void reset_expire_timer();
        void on_discovery_expired();
        void handle_first_node();

        boost::asio::steady_timer discovery_timer_;
        boost::asio::steady_timer expire_timer_;

        bool map_received_ = false;
        uint64_t assigned_uuid_ = 0;
};

}

#endif