#ifndef BROKER_WORKER_STATE_H
#define BROKER_WORKER_STATE_H

#include "broker/state/broker_state.hpp"
#include "common/protocol/broker_message.hpp"

#include <cstdint>
#include <boost/asio/steady_timer.hpp>

namespace chat::broker {

class WorkerState final : public BrokerState {
    public:
        WorkerState(BrokerState&& base, uint64_t leader, uint64_t epoch);
        WorkerState(BrokerState&& base, uint64_t leader, uint64_t epoch, uint64_t first_index);
        WorkerState(const WorkerState& other) = delete;
        WorkerState &operator=(const WorkerState& other) = delete;
        ~WorkerState() override;
        // -- Logger Utils
        constexpr std::string name() const override { return "WORKER"; }
        // -- Discovery
        void restart_timers() override;
        void stop_timers() override;
        void on_leave(const BrokerLeaveMessage& msg) override;
        void on_endquiescence(const EndQuiescenceMessage& msg) override;
        // -- Normal operation --
        void on_logappend(const LogAppendMessage& msg) override;
        void on_logcommit(const LogCommitMessage& msg) override;
        void on_retransmit(const RetransmitMessage& msg) override;
        // -- Elections --
        void on_requestvote(const RequestVoteMessage& msg) override;
        void on_voteack(const VoteAckMessage& msg) override;
        // -- Dropped --
        void on_sendreq(const SendReqMessage& msg) override;
        void on_discovery(const DiscoveryMessage& msg) override;
        void on_logack(const LogAckMessage& msg) override;
        void on_electionkeepalive(const ElectionKeepAliveMessage& msg) override;
        void on_retransmitreq(const RetransmitRequestMessage& msg) override;
        void on_map(const BrokerMapMessage& msg) override;
        // -- Client Handling
        void on_clientsendreq(const ClientSendRequestMessage& msg) override;
    private:
        void reset_leader_timeout();
        void on_leader_timeout();
        
        uint64_t leader_uuid_;
        
        boost::asio::steady_timer leader_timeout_timer_;
};

} //namespace chat::broker

#endif
