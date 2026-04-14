#ifndef BROKER_LEADER_STATE_H
#define BROKER_LEADER_STATE_H

#include "state/broker_state.hpp"

#include <boost/asio/steady_timer.hpp>
#include <boost/asio/ip/udp.hpp>
#include <chrono>
#include <cstdint>
#include <optional>
#include <unordered_map>

namespace chat::broker {

class LeaderState final : public BrokerState {
    public:
        LeaderState(BrokerState&& base, uint64_t epoch, bool quiescent);
        LeaderState(const LeaderState& other) = delete;
        LeaderState &operator=(const LeaderState& other) = delete;
        ~LeaderState() override;

        std::string name() const override { return "LEADER"; }
        // -- Discovery and map handlers --
        void on_discovery(const DiscoveryMessage& msg) override;
        void on_mapack(const MapAckMessage& msg) override;
        void on_leave(const BrokerLeaveMessage& msg) override;
        // -- Normal operation --
        void on_logappend(const LogAppendMessage& msg) override;
        void on_logack(const LogAckMessage& msg) override;
        void on_logcommit(const LogCommitMessage& msg) override;
        void on_newmessage(const NewChatMessage& msg) override;
        void on_retransmitreq(const RetransmitRequestMessage& msg) override;
        // -- Dropped messages
        void on_retransmit(const RetransmitMessage& msg) override;
        void on_voteack(const VoteAckMessage& msg) override;
        void on_map(const BrokerMapMessage& msg) override;
        void on_join(const BrokerJoinMessage& msg) override;
        void on_endquiescence(const EndQuiescenceMessage& msg) override;
    private:
        uint64_t generate_uuid();
        void yield_leadership(uint64_t leader, uint64_t epoch);
        void start_append_broadcast();
        void start_liveness_check();
        void check_liveness();
        void remove_broker(uint64_t uuid, const std::string& reason);
        void enter_quiescence();
        void exit_quiescence_and_start_operation();
        void check_quorum();
        void restart_as_init();

        bool quiescent_;

        uint64_t epoch_;
        boost::asio::steady_timer append_timer_;
        boost::asio::steady_timer quiescent_discovery_timer_;
        boost::asio::steady_timer liveness_timer_;

        std::optional<uint64_t> current_commit_index_;
        std::unordered_map<uint64_t, uint64_t> match_index_;

        // Liveness tracking
        std::unordered_map<uint64_t, std::chrono::steady_clock::time_point> last_ack_time_;
        // Pending joins with timestamps for cleanup
        uint64_t next_uuid_counter_;
        struct PendingJoin {
            boost::asio::ip::udp::endpoint endpoint;
            std::chrono::steady_clock::time_point created_at;
        };
        std::unordered_map<uint64_t, PendingJoin> pending_joins_;
};

} //namespace chat::broker

#endif
