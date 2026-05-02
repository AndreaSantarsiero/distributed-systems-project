# Broker Protocol

This is a draft of the protocol that is going to be updated as project progresses, to be used as an internal reference to broker-broker logic.

## Terminology

+ Broker \
Host sharing a LAN with other Brokers, in charge of responding to any client requests and holds the current chat state.

+ Client \
Host residing on any network, able to connect to Brokers and send requests to them, used only by users partaking in chats, holds no authority over state of the chat itself.

+ Epoch \
A particular interval in time where the chat can either be up and working, due to a present leader host that arbitrates the integrity of the state, or not working and in the process of electing a new leader or updating the state of the Broker set on the network.

+ Index \
A non decreasing unique uint64_t number that directly identifies a log entry, by default the log tracks any chat message, broker join or broker leave as to allow any user to reconstruct the current state of the chat and broker network by applying all log entries in order.

+ Worker \
A broker whose job is simply replicating and propagating updates to the state to its main storage and connected clients, keeping a best effort updated replicated log of what happens. Can become a leader if it timeouts.

+ Leader \
A broker that is charge of mantaining the state of the data and holds absolute authority over the ordering and handling of events, any client event is forwarded and handled, and only then is applied to the state if integrity constraints are met.

+ Election \
A particular epoch in which, due to a omission failure on the leader part, the network is left leaderless and the remaining members must agree on the next leader, policies and procedures are detailed below.

+ Discovery \
Act of a newly created broker starting up and integrating itself in an already running replicated broker network, or acting to coagulate into a forming one, to then await satisfaction of starting conditions for a reliable network.

# Protocol

## Normal Operation:

Workers do not change their own replicated states out of their own accord, but instead await confirmation upon each action from the leader.

Clients communicate with any broker on the network, be it the leader or any other worker broker. They send [A new chat message request](#clientsendrequestmessage) to any broker, which will generate a local request id with which it will forward a [Request to the leader to append the client's message](#sendreqmessage), the leader mantains a record of all last-appended request ids for each broker, allowing it to detect in-order arrival of requests, upon successful arrival of an in-order request, the leader will append it to the log and propagate it with a [LogAppendMessage](#logappendmessage), Entries appended to the log include the uuid of the broker that generated them, and a request id if applicable, joins and leaves from the network are also appended to the log in order to maintain a consistent map of the brokers composing the network.

Upon receiving a new entries where the sender uuid matches their own, a broker maps the log index to the request id, allowing it to eventually ack the request to the clients when the entry is definitively committed, allowing for sequential ordering of client messages across the whole broker network. 

The leader periodically broadcasts a [List of new messages to append to the local replicated log](#logappendmessage) with a period of [AppendT](#appendt), containing all uncommited messages that may lack acks, this list may be empty if no messages occurred and is used as a keepalive, the message also includes the last committed message on the leader's log, which may be used to issue [Retransmit request](#retransmitrequest) of missed entries by the worker brokers.

Upon receival of Log entries that were not appended before, the clients will reply with an ack concering each added entry.

Leader only applies entries when acked by a majority of the active brokers, (n/2 + 1 of n brokers), at which point it will send a [Commit Message](#logcommitmessage) for that entry, workers receiving commit for a message past the one they're expecting will pull using a [Retransmit request](#retransmitrequest), including their last index received.

## Leader election

Each worker holds a randomized [Timeout Period](#timeoutduration), upon not receiving [A list from the leader](#appendlogmessage) for that duration, the worker in question will broadcast to the rest of the network a [Request for the network's consensus](#requestvotemessage) appending its id, the epoch the election will represent, and its last stored log entry index (epoch + index).

Upon receival of the request vote message other workers may either agree to vote by [acking the message](#voteackmessage), or starting a new election term and send a new [Request for a vote](#requestvotemessage) if **their log index is higher** than the one requesting votes, if the log indexes are equal, **then votes must go to the one with the higher id.**

Upon receiving **n/2 + 1 acks** a broker knows it can reliably become leader, as the logmatching property of raft + the append log commit mechanism will ensure that if any better logs were present, at least n/2 + 1 of then would've existed.

At the end of the election, the workers that were missing messages may send a [request to the new leader asking for the messages they didn't have](#retransmitrequest) by including their log index, upon which the new leader will reply with all messages from that index to the present. Leader will reply with [A list of all messages until last commited from index requested](#retransmitmessage)

## Broker discovery

Upon startup a broker will periodically broadcast a [Discovery Message](#discoverymessage) with period [DiscoveryT](#discoveryt), for a duration [DiscoveryExpireDuration](#discoveryexpireduration).

Three cases may happen then:

### Case 1
Upon receival an active leader receives the message and replies with a [Map of the Currently active brokers](#brokermapmessage), and a new uuid given by the leader, and, after the new broker acked it, an entry detailing the join will be appended to the replicated log, signaling to all the other brokers a new one has joined the network, marking the start of a new epoch.

During any step of this process the new broker will start a new timer, with the same DiscoveryExpireDuration, upon expiration the broker will assume the leader has crashed and will repeat the discovery process from scratch to either integrate into the network as soon as the election has finished, or segueing into [Case 3](#case-3)

### Case 2
No broker is present, the timeout expires and the new broker assumes its role as the leader of a newly forming replicated network with epoch 0.

### Case 3
Brokers are present, but not in enough number to be fault reliant (Minimum is 3), so the leader of this incomplete network replies in the same way as case 1, the new broker knows the map is too small and therefore awaits a [Message](#endquiescencemessage) from the leader to start operation, upon which starting a new epoch and resuming operation.

## Broker Network Mantainance

The leader of a normally operating network will keep track of every worker member of the network, by using the acks to the log append messages as keep alives, if a broker timeouts a leave entry will be appended to the log to propagate the new state of the broker network, a broker may gracefully leave by broadcasting a [BrokerLeaveMessage](#brokerleavemessage), which will be forwarded to the leader and then applied as normal.
This process may happen even if a broker crashes during an election, in that case the new leader will posthumously timeout and then signal to the rest of the network a new epoch.
If by leaving a broker leaves the network too small to restart, the leader holds the state, and upon regaining the necessary numbers will send a [Signal](#endquiescencemessage) to restart operation, if the one crashing to leave the network too small is the leader, the two workers will either choose the most recent log or the highest id in case of log parity, and then go quiescent.

# Messages WIP (Received by broker, check [client protocol file for messages received by client](CLIENT_PROTOCOL.md#messages-wip))

Every message is preceded by a byte indicating its type and id, so any message structure can be checked and verified to be correct.

## Sent by brokers.

### SendReqMessage
W -> L (will be forwarded to leader if needed)
    - uint64_t uuid - uuid of worker sending message
    - uint64_t req_id - broker side request id 
`   - uint64_t last_acked - broker last request for which an index has been associated
    - std::string message - Message to add to chat

### LogAppendMessage 
L -> W broadcast

    /* EntryData = variant of (std::string (msg), NetDescriptor (broker_join), uint64_t (broker_leave)) */
    /* Entry = {uint64_t epoch, uint64_t index, uint64_t sender, uint64_t request_id, EntryData}*/
    - uint64_t leader_uuid - current leader uuid
    - uint64_t current_epoch - current leader epoch
    - uint64_t latest_committed - latest committed message on leader log
    - std::vector<Entry> - vector of uncommited entries

### LogAckMessage
W -> L point 2 point

    - uint64_t uuid - id of worker acking
    - uint64_t last_acked - last acked request on worker side
    - uint64_t epoch - broker epoch at time of ack
    - uint64_t index - index of entry to ack, UINT64_MAX if none to ack exist

### LogCommitMessage
L -> W point 2 point

     - uint64_t leader_uuid - current leader uuid
    - uint64_t epoch - epoch on leader at time of commit
    - uint64_t index - index of entry to commit

### RetransmitRequestMessage
W -> L point 2 point

    - uint64_t uuid - id of worker requesting
    - uint64_t epoch - epoch on worker at time of request
    - uint64_t index - last index on worker log

### RetransmitMessage
L -> W point 2 point

    /* EntryData = variant of (std::string (msg), NetDescriptor (broker_join), uint64_t (broker_leave)) */
    /* Entry = {uint64_t epoch, uint64_t index, uint64_t sender, uint64_t request_id, EntryData}*/
    - uint64_t leader_uuid - uuid of sender
    - std::vector<Entry> - vector of retransmitted entries

### RequestVoteMessage
W -> W broadcast

    - uint64_t uuid - id of broker requesting vote
    - uint64_t term - term on broker at time of request
    - uint64_t index - latest index on broker log

### VoteAckMessage
W -> W point 2 point

    - uint64_t uuid - id of worker acking vote
    - uint64_t term - term of vote ack

### DiscoveryMessage
W -> L broadcast

    /*Empty*/, not needed

### BrokerMapMessage
L -> W point 2 point 

    /* NetDescriptor = {uint64_t uuid, std::string address, uint16_t port} */
    - uint64_t assigned - uuid the leader assigned the new broker
    - uint64_t leader - uuid of current leader
    - uint64_t epoch - epoch after join
    - uint64_t starting - index of worker's corresponding join message
    - std::vector<NetDescriptor> - list of brokers active as of now.
    /* Map built by broker iterating through vec, to simplify serialization */

### MapAckMessage
W -> L point 2 point

    - uint64_t uuid - repeating the new uuid to leader, confirm agreement

### BrokerLeaveMessage
L -> W point 2 point

    - uint64_t uuid - broker that is leaving

### EndQuiescenceMessage
L -> W point 2 point

    uint64_t epoch - starting epoch number in case server went quiescent while running. (not always zero)

## Sent by clients.

The brokers check if the uuid is mapped to the address sending the request, validating host authenticity.

### ClientConnectionRequestMessage
C -> W point 2 point

    - Message is empty and serves just as a magic number.

### ClientKeepAliveMessage
C -> W point 2 point

    - uint64_t client_uuid - uuid to properly validate request is coming from a connected user
    - uint64_t oldest_req - oldest un-acked client req id on client side
    - uint64_t latest_index - latest committed index on client's log

### ClientSendRequestMessage
C -> W point 2 point

    - uint64_t client_uuid - uuid to properly validate request is coming from a connected user
    - uint64_t reqid - client-side request id to keep order of client messages.
    - std::string message - string to send to all other users on the chat

### ClientDisconnectionRequest
C -> W point 2 point

    - uint64_t client_uuid - uuid of client disconnecting.

# Configurable Parameters

### AppendT
Period of the broadcasting of new log entries to append, should be frequent enough to warrant no timeout being triggered without reasonable doubt about the link's reliability being questioned. Example value: 50ms.

### TimeoutDuration
Randomized per-broker timeout duration such that upon no [AppendLogMessage](#AppendLogMessage) being received for this duration, the leader must be assumed faulty, non-responsive or in general not reliable enough anymore, and thus triggering an election, must have a lower bound way larger than [AppendT](#AppendT) to not trigger accidentally due to link latency, but also have a upper bound low enough to not incur too much latency before an election and thus a restoration of service to clients. Example value: [200ms, 370ms].

### DiscoveryT
Period for network discovery requests. Example value: 100ms.

### DiscoveryExpireDuration
The maximum time a broker waits during discovery before concluding that no leader is present (Case 2), or the duration that is restarted while the join handshake is in progress (Case 1). Implementations use a randomized duration per broker within a fixed interval, so concurrent starts are less likely to expire together.

### Concurrent Discovery
If there is no active leader, multiple brokers can broadcast discoveries simultaneously. Non-leader brokers do not have to respond to another broker's discovery; only the leader who responds with BrokerMapMessage will do so.
To prevent two brokers from expiring the discovery timer at the same time and claiming the role of leader, a time is drawn from a randomized interval.
If exactly two brokers are present during cluster formation and both time out discovery without receiving BrokerMapMessage in an overlapping window, they may both assume leadership 
Implementations MAY resolve this by a coordinated rediscovery: upon detecting conflicting leadership on the LAN (for example, two distinct periodic LogAppendMessage sources, or another implementation-defined signal), both brokers abandon the leader role, clear any provisional cluster identity state, and return to the startup behaviour in Broker discovery: periodic DiscoveryMessage broadcasts and a fresh DiscoveryExpireDuration draw.


### Broker UUID
Until the new broker receives the BrokerMapMessage, it doesn't have a leader-assigned broker ID to use in the protocol. After receiving it, its LAN ID is the UUID the leader put in that message; the broker confirms this with MapAckMessage, repeating the same value.

### MapAck Routing

After accepting the map, the incoming broker sends a MapAckMessage to the current leader using the address and port of the NetDescriptor whose UUID matches the lead field of the BrokerMapMessage.

### EndQuiescence Delivery

The EndQuiescenceMessage is sent by the leader to all brokers on the LAN (same pattern as other "network-wide" broker signals), not as a single private message to a single worker. Recipients adopt the indicated starting epoch and exit quiescence.


