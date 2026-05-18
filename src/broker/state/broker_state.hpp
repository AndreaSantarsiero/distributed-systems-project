#ifndef BROKER_STATE_H
#define BROKER_STATE_H

#include "broker/log/log_state.hpp"
#include "broker/network/network_map.hpp"
#include "broker/protocol/message_handler.hpp"
#include "common/protocol/broker_message.hpp"
#include "common/utils/logger.hpp"

#include <boost/asio/steady_timer.hpp>
#include <chrono>
#include <unordered_map>

namespace chat::broker {

class IBroker;

namespace ba = boost::asio;

std::size_t majority(std::size_t how_many);

class BrokerState : public MessageHandler {
    public:
        virtual ~BrokerState();
        constexpr virtual std::string name() const { return "BASE"; }
        virtual void restart_timers();
        virtual void stop_timers();
    protected:
        BrokerState(IBroker& broker);
        BrokerState(BrokerState&& other);
        BrokerState &operator=(BrokerState&& other) = delete;
        BrokerState(const BrokerState& other) = delete;
        BrokerState &operator=(const BrokerState& other) = delete;
        // -- Log Utilities
        void log(LogLevel::Level lvl, std::string_view msg) const;
        // -- Normal function
        IBroker& broker();
        const IBroker& broker() const;
        LogState& log();
        BrokerMap& broker_map();
        void apply_entry(const Entry& entry);
        bool is_quiescent() const;
        void enter_quiescence();
        void leave_quiescence();
        // -- Request Handling
        std::vector<SendReqMessage>& get_pending_requests();
        void map_index_to_req(uint64_t index, uint64_t req);
        void commit_request_id(uint64_t index);
        uint64_t generate_next_broker_req() const;
        uint64_t last_acked_req() const;
        // -- Client Handling
        BrokerMap& client_map();
        uint64_t store_client_request(const ClientSendRequestMessage& msg);
        void on_clientconnreq(const ClientConnectionRequestMessage& msg) override;
        void on_clientdisconnect(const ClientDisconnectionRequestMessage& msg) override;
        void on_clientkeepalive(const ClientKeepAliveMessage &msg) override;
        virtual void on_clientsendreq(const ClientSendRequestMessage& msg) override = 0;
        void reset_liveness_timestamp(uint64_t client_uuid);
    private:
        void disconnect_client(uint64_t client_uuid);
        void client_liveness_cb();
        // -- State
        IBroker& broker_;
        LogState log_state_;
        BrokerMap net_map_;
        bool quiescent_;
        // -- Broker to broker requests
        std::vector<SendReqMessage> pending_reqs_;
        std::unordered_map<uint64_t, uint64_t> index_to_req_;
        std::unordered_map<uint64_t, std::pair<uint64_t, uint64_t>> breq_to_clientreq_;
        uint64_t acked_req_id_;
        // -- Client handling
        BrokerMap client_map_;
        // last acked - how many ongoing.
        std::unordered_map<uint64_t, std::pair<uint64_t, uint64_t>> client_req_status_;
        std::unordered_map<uint64_t, std::chrono::steady_clock::time_point> last_client_keepalive_;
        ba::steady_timer client_liveness_timer_;
};

} //namespace chat::broker

#endif