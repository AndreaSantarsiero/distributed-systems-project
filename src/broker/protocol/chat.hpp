#include <cstdint>



namespace chat::broker {

    enum class MsgType : uint16_t {
        // Leader election process
        ANNOUNCE_ELECTION,      // Broker --> AllBrokers: Start new elections and propose himself as candidate
        VOTE,                   // Broker --> Candidate: Vote for a new leader
        ANNOUNCE_NEW_LEADER,    // Leader --> AllBrokers: Announce the new leader

        // New message to be broadcasted
        NEW_MESSAGE_REQUEST,    // Broker --> Leader: Request to broadcast a new message
        ANNOUNCE_NEW_MESSAGE,   // Leader --> AllBrokers: Announce a new message to be broadcasted
        ACK_MESSAGE,            // Broker --> Leader: Acknowledge receipt of new message
        APPEND_LOG,             // Leader --> AllBrokers: Broadcast the ordered message (plus basic info)
        APPEND_LOG_ACK,         // Broker --> Leader: Acknowledge receipt of the ordered message

        // Retrieving old messages
        PULL_OLD_MESSAGES,      // Broker --> Leader or AllBrokers: request already hacked messages to the network (from epoch x, message y)
        SEND_OLD_MESSAGES       // Broker --> Broker: answers the previous request (only if the broker has all the missing elements)
    }
}