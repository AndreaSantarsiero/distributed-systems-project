#pragma once

#include <cstdint>
#include <string>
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
        JOIN_REQUEST,   // Client --> Broker: Request to join
        JOIN_ACK,       // Broker --> Client: Join acknowledgment
        PING,           // Client <-> Broker: Keep-alive
        SEND,           // Client --> Broker: Send a message
        SEND_ACK,       // Broker --> Client: Send acknowledgment
        DELIVER,        // Broker --> Client: Deliver an ordered message
    };
}