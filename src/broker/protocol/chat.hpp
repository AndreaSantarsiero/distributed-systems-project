#include <cstdint>



namespace chat::broker {

    enum class MsgType : uint16_t {
        // Leader election process
        PING,                   // Leader <-> AllBrokers: Leader is still alive (and share its info)
        ANNOUNCE_ELECTION,      // Broker --> AllBrokers: Start new leader election
        VOTE,                   // Broker --> AllBrokers: Vote for a new leader
        ANNOUNCE_NEW_LEADER,    // Leader --> AllBrokers: Announce the new leader

        // New message to be broadcasted
        NEW_MESSAGE_REQUEST,    // Broker --> Leader: Request to broadcast a new message
        ANNOUNCE_NEW_MESSAGE,   // Leader --> AllBrokers: Announce a new message to be broadcasted
        ANNOUNCE_ACK,           // Broker --> Leader: Acknowledge receipt of new message
        BROADCAST_MESSAGE,      // Leader --> AllBrokers: Broadcast the ordered message

        // Retrieving old messages
        PULL_OLD_MESSAGES,      // Broker --> ALlBrokers: request already hacked messages to the network (from epoch x, message y)
        SEND_OLD_MESSAGES       // Broker --> Broker: answers the previous request (only if the broker has all the missing elements)
    }
}