# Client protocol

This is a draft of the protocol that is going to be updated as project progresses, to be used as an internal reference to client-broker logic.

## Terminology

+ Broker \
Host sharing a LAN with other Brokers, in charge of responding to any client requests and holds the current chat state.

+ Client \
Host residing on any network, able to connect to Brokers and send requests to them, used only by users partaking in chats, holds no authority over state of the chat itself.

+ Epoch \
A particular interval in time where the chat can either be up and working, due to a present leader host that arbitrates the integrity of the state, or not working and in the process of electing a new leader or updating the state of the Broker set on the network.

+ Index \
A non decreasing unique uint64_t number that directly identifies a log entry, by default the log tracks any chat message, broker join or broker leave as to allow any user to reconstruct the current state of the chat and broker network by applying all log entries in order.

# Protocol

## Identification

To aid in acking a message when it is committed every client is identified by a tuple of uint64_t numbers, the uuid of the broker it is connected to and its own broker-assigned uuid, i.e. the tuple <1, 1> uniquely identifies client #1 connected to broker #1, and so forth, this identification is transparent to all clients and is only used by the leader to identify client requests.

## Connection

Connection starts with a client sending a [ClientConnectionRequest message](BROKER_PROTOCOL.md#ClientConnectionRequestMessage), upon which the broker will reply with an [Confirmation message](#ClientConnectionAckMessage) with their assigned id, and log index at connection, clients will use the id to sign all other client-broker messages, after successfully connecting to the broker network, while connected clients will periodically transmit [KeepAlives](BROKER_PROTOCOL.md#ClientKeepAliveMessage) to the broker, a timeout will lead to a disconnection and discarding of any ulterior messages carrying that user-id.

The client shall automatically disconnect upon not receiving from the broker for an appropriate period [TimeoutT](#TimeoutT).

Clients can gracefully disconnect by sending a [ClientDisconnectionRequest](BROKER_PROTOCOL.md#ClientDisconnectionRequestMessage)

## Message sending and receiving

A client may send a [ClientSendRequest message](BROKER_PROTOCOL.md#ClientSendRequestMessage) to the broker, and save the message in a buffer, the broker receving this message will [Ack the request](#ClientSendRequestAckMessage), the broker shall then handle the request as a NewChatMessage in the broker network, including a pair `<broker_uuid, req_id>` which identifies the request for the leader, allowing for causal ordering to be mantained.

Clients keep track of their requests with a local req_id used by the broker to make sure no requests have been omitted, handling requests only in order, clients will clear the requests from the local buffer only upon receival of the respective ack.

To receive messages, the client's [KeepAlives](BROKER_PROTOCOL.md#ClientKeepAliveMessage) will include the latest committed index in the log, upon which the broker shall reply with the [list of committed messages](#ClientCommittedSinceMessage) since that index, the list can possibly be empty, and will simply serve to reset the timeout timer.

# Messages WIP (Received by client, check [broker protocol file for messages received by broker](BROKER_PROTOCOL.md#messages-wip))

Every message is preceded by a byte indicating its type and id, so any message structure can be checked and verified to be correct.

### ClientConnectionAckMessage
B -> C point 2 point

    - uint64_t broker_uuid - uuid of the broker the client connected to
    - uint64_t assigned_uuid - uuid assigned to client by broker identifying the connection.
    - uint64_t committed_index - committed log index at time of connection

### ClientSendRequestAckMessage
B -> C point 2 point

    - uint64_t req_id - client request id identifying message.
    - bool result - whether the request was refused (false) or accepted (true).

### ClientCommittedSinceMessage
B -> C point 2 point

    /* ClientEntryData = std::optional<ChatMessage> */
    /* ClientEntry = {uint64_t epoch, uint64_t index, ClientEntryData} */

    - uint64_t latest_index - latest committed index on broker
    - uint64_t latest_acked_req - latest request id from the client that was processed
    - std::vector<ClientEntry> all messages that client hasn't yet committed
