#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "utils/types.hpp"



/**
 * @file chat.hpp
 * @brief Common message definitions for client-broker communication
 */
namespace chat::common {

    /**
     * @brief Message types for client-broker communication
     */
    enum class MsgType : uint16_t { 
        JOIN,      // Client --> Broker: Request to join
        PING,      // Client <-> Broker: Keep-alive
        SEND,      // Client --> Broker: Send a message
        DELIVER,   // Broker --> Client: Deliver an ordered message
    };

    // Mapping for enum to string in JSON
    NLOHMANN_JSON_SERIALIZE_ENUM(MsgType, {
        {MsgType::JOIN, "JOIN"},
        {MsgType::PING, "PING"},
        {MsgType::SEND, "SEND"},
        {MsgType::DELIVER, "DELIVER"},
    })



    /**
     * @brief Payload structure for JOIN message
     */
    struct JoinPayload {
        types::SessionId session_id;
        std::string username;
    };
    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(JoinPayload, session_id, username)

    /**
     * @brief Payload structure for PING message
     */
    struct PingPayload {
        types::SessionId session_id;
        uint64_t timestamp;
    };
    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PingPayload, session_id, timestamp)

    /**
     * @brief Payload structure for SEND message
     */
    struct SendPayload {
        types::SessionId session_id;
        types::VectorClock causal_clock;
        uint64_t timestamp;
        std::string text;
    };
    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SendPayload, session_id, causal_clock, timestamp, text)

    /**
     * @brief Payload structure for RECEIVE message
     */
    struct DeliverPayload {
        types::SessionId session_id;
        types::VectorClock causal_clock;
        uint64_t total_order_seq;
        uint64_t timestamp;
        std::string from;
        std::string text;
    };
    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(DeliverPayload, session_id, causal_clock, total_order_seq, timestamp, from, text)


    /**
     * @brief Generic message container for communication
     */
    struct Message {
        MsgType type;
        nlohmann::json payload;
    };
    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Message, type, payload)
}