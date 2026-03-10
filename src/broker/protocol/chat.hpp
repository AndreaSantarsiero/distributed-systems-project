#include <cstdint>



namespace chat::broker {

    enum class MsgType : uint16_t {
        // Leader election process
        ANNOUNCE_ELECTION,      // Broker --> AllBrokers: Start new elections and propose himself as candidate
        VOTE,                   // Broker --> Candidate: Vote for a new leader
        ANNOUNCE_NEW_LEADER,    // Leader --> AllBrokers: Announce the new leader

        // Epoch management
        NEW_EPOCH_REQUEST,      // Broker --> Leader: Request to start a new epoch
        ANNOUNCE_NEW_EPOCH,     // Leader --> AllBrokers: Announce the beginning of a new epoch

        // New message to be broadcasted
        NEW_MESSAGE_REQUEST,    // Broker --> Leader: Request to broadcast a new message
        ANNOUNCE_NEW_MESSAGE,   // Leader --> AllBrokers: Announce a new message to be broadcasted
        ACK_MESSAGE,            // Broker --> Leader: Acknowledge receipt of new message
        APPEND_LOG,             // Leader --> AllBrokers: Broadcast the ordered message (plus basic info)
        APPEND_LOG_ACK,         // Broker --> Leader: Acknowledge receipt of the ordered message

        // Retrieving old messages
        PULL_OLD_MESSAGES,      // Broker --> Leader: request already hacked messages (from epoch x, message y)
        SEND_OLD_MESSAGES       // Leader --> Broker: answers the previous request
    };
}