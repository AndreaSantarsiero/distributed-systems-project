#pragma once

#include <cstdint>
#include <string>
#include <vector>



/**
 * @file chat.hpp
 * @brief Common message definitions for client-broker communication
 */
namespace chat::common {

    /**
     * @brief Vector clock to track causal relationships
     * Each element represents the version for a specific broker or client
     */
    using VectorClock = std::vector<uint32_t>;
    
    /**
     * @brief Simple session identifier
     */
    using SessionId = std::string;



    /**
     * @brief Message types for client-broker communication
     */
    enum class MsgType : uint16_t { 
        JOIN,      // Client --> Broker: Request to join
        PING,      // Client <-> Broker: Keep-alive
        SEND,      // Client --> Broker: Send a message
        DELIVER,   // Broker --> Client: Deliver an ordered message
    };



    /**
     * @brief Payload structure for JOIN message
     */
    struct JoinPayload {
        SessionId session_id;
        std::string username;
    };

    /**
     * @brief Payload structure for PING message
     */
    struct PingPayload {
        SessionId session_id;
        uint64_t timestamp;
    };

    /**
     * @brief Payload structure for SEND message
     */
    struct SendPayload {
        SessionId session_id;
        VectorClock causal_clock;
        uint64_t timestamp;
        std::string text;
    };

    /**
     * @brief Payload structure for RECEIVE message
     */
    struct DeliverPayload {
        SessionId session_id;
        VectorClock causal_clock;
        uint64_t total_order_seq;
        uint64_t timestamp;
        std::string from;
        std::string text;
    };


    /**
     * @brief Generic message container for communication
     */
    struct Message {
        MsgType type;
        // Payload
    };
}