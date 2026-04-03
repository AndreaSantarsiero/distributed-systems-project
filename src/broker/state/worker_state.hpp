#ifndef BROKER_WORKER_STATE_H
#define BROKER_WORKER_STATE_H

#include "state/broker_state.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <boost/asio/steady_timer.hpp>

namespace chat::broker {

class WorkerState final : public BrokerState {
    public:
        static constexpr auto TIMEOUT_MIN = std::chrono::milliseconds(200);
        static constexpr auto TIMEOUT_MAX = std::chrono::milliseconds(370);

        WorkerState(BrokerState&& base, uint64_t epoch);
        WorkerState(const WorkerState& other) = delete;
        WorkerState &operator=(const WorkerState& other) = delete;
        ~WorkerState() override;

        // -- Discovery-related: other brokers joining/leaving --
        void on_join(const BrokerJoinMessage& msg) override;
        void on_leave(const BrokerLeaveMessage& msg) override;
        void on_endquiescence(const EndQuiescenceMessage& msg) override;

        // -- Normal operation --
        void on_logappend(const LogAppendMessage& msg) override;
        void on_logcommit(const LogCommitMessage& msg) override;
        void on_retransmit(const RetransmitMessage& msg) override;
        void on_newmessage(const NewChatMessage& msg) override;

        // -- Elections --
        void on_requestvote(const RequestVoteMessage& msg) override;
        void on_voteack(const VoteAckMessage& msg) override;

        // -- Ignore leader and init messages --
        void on_discovery(const DiscoveryMessage& msg) override;
        void on_logack(const LogAckMessage& msg) override;
        void on_retransmitreq(const RetransmitRequestMessage& msg) override;
        void on_map(const BrokerMapMessage& msg) override;
        void on_mapack(const MapAckMessage& msg) override;

    private:
        void reset_leader_timeout();
        void on_leader_timeout();
        void initiate_election();
        void enter_quiescence();

        uint64_t epoch_;
        bool quiescent_{false};
        boost::asio::steady_timer leader_timeout_timer_;
        std::optional<uint64_t> leader_uuid_;
};

}

#endif
