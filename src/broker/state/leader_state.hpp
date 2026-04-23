#ifndef BROKER_LEADER_STATE_H
#define BROKER_LEADER_STATE_H

#include "broker/state/broker_state.hpp"
#include "common/protocol/broker_message.hpp"

#include <boost/asio/steady_timer.hpp>
#include <boost/asio/ip/udp.hpp>
#include <chrono>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>

namespace chat::broker {

class LeaderState final : public BrokerState {
    public:
        LeaderState(BrokerState&& base, uint64_t epoch, bool quiescent);
        LeaderState(const LeaderState& other) = delete;
        LeaderState &operator=(const LeaderState& other) = delete;
        ~LeaderState() override;

        constexpr std::string name() const override { return "LEADER"; }
        // -- Discovery and map handlers --
        void on_discovery(const DiscoveryMessage& msg) override;
        void on_mapack(const MapAckMessage& msg) override;
        void on_leave(const BrokerLeaveMessage& msg) override;
        // -- Normal operation --
        void on_sendreq(const SendReqMessage& msg) override;
        void on_logappend(const LogAppendMessage& msg) override;
        void on_logack(const LogAckMessage& msg) override;
        void on_logcommit(const LogCommitMessage& msg) override;
        void on_retransmitreq(const RetransmitRequestMessage& msg) override;
        void on_requestvote(const RequestVoteMessage& msg) override;
        // -- Dropped messages
        void on_retransmit(const RetransmitMessage& msg) override;
        void on_voteack(const VoteAckMessage& msg) override;
        void on_map(const BrokerMapMessage& msg) override;
        void on_endquiescence(const EndQuiescenceMessage& msg) override;
        // - Client Handling
        void on_clientsendreq(const ClientSendRequestMessage& msg) override;
    private:
        uint64_t generate_uuid();
        void append_entry(Entry entry);
        void yield_leadership(uint64_t leader, uint64_t epoch);
        void remove_broker(uint64_t uuid, const std::string& reason);
        void check_quorum();
        void log_append_cb();
        void liveness_cb();
        
        // Request Handling.
        std::unordered_map<uint64_t, uint64_t> last_acked_;
        // Replicated state management.
        bool quiescent_;
        std::unordered_map<uint64_t, std::unordered_set<uint64_t>> acks_;
        // Liveness tracking
        std::unordered_map<uint64_t, std::chrono::steady_clock::time_point> last_ack_time_;
        // Pending joins with timestamps for cleanup
        struct PendingJoin {
            boost::asio::ip::udp::endpoint endpoint;
            std::chrono::steady_clock::time_point created_at;
        };
        std::unordered_map<uint64_t, PendingJoin> pending_joins_;
        //Timers
        ba::steady_timer append_timer_;
        ba::steady_timer liveness_timer_;
};

} //namespace chat::broker

#endif
