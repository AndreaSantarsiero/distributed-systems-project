# Broker Module

## Assumptions
- No byzantine behavior
- Clients, brokers and network link may fail, but no partitions happen
- Since all brokers are connected to the same LAN, we can use IP+Port to identify each broker instance unambiguously. UUID can be also a valid option

---

## Goal
The goal for this broker protocol is to reach Consistency and Availability. To do so, the CAP Theorem forces us to not handle network partitions. This is not considered a problem since we assume that no network partitions will happen.

---

## Initialization
When a new instance of a broker is created, it waits for a PING message to discover which is the current leader. From this point there are two possible scenarios:
1) **The leader exists and it's alive:** the broker will receive a PING message containing info about the current leader and epoch
2) **The leader failed or doesn't exists:** after waiting for some time, the broker starts new elections
The leader periodically broadcast PING messages to reset the other broker's timeout and avoid new elections.

---

## Leader elections
If a leader doesn't exist yet, crashes or becomes unavailable for a sufficiently long time, new elections will start. All the broker instances have their own (slightly different) timeout, and when one of them expires, its broker will start new elections broadcasting an ANNOUNCE_ELECTION message and propose himself as a new leader. 
An ANNOUNCE_ELECTION message should contain:
- the last valid epoch, with info regarding its leader ID 
- the last acked message of the candidate regarding to that epoch
- the current epoch (related to these new elections)
- the ID, IP and Port of the candidate

When a broker receives an ANNOUNCE_ELECTION message, it can behave in the following ways:
1) Regarding the last valid epoch and acked message:
    - **They are the same as the candidate's ones** goes directly to the second step
    - **The candidate has more messages** broadcast a PULL_OLD_MESSAGES, waits for the answer and then continues with step two
    - **The candidate has less messages** broadcast a SEND_OLD_MESSAGES with the missing ones and starts new elections
2) Regarding the vote:
    - **Its IP+Port is lower than the candidate:** the broker vote for the candidate
    - **Its IP+Port is higher than the candidate:** the broker start new elections and vote for himself
Every time a new election is started, a new epoch is created, making the old election outdated.  
Once a broker reaches majority of the votes on the latest epoch, it becomes the leader of that epoch and the election process is considered finished.
An election should be also the occasion to sinchronize the majority of the brokers to the same history of acked messages in order to guarantee Consistency and Availability into the network

---

## Ping message
To avoid congesting the LAN network with broadcasted info requests while also guaranteeing **Availability** and **Consistency**, we must share multiple useful informations atached to the PING message. Since a broker can't ack a message if he didn't retrieve the previous ones, we need to share info about the last acked message and a protocol to retrieve the old ones. That's why we decided to put inside the PING message:
- the current epoch
- the ID, IP and Port of its leader
- the (causal relationship) ID of the lask acked message

Everytime a broker acks a message, he stores it into an ordered list
if a broker discovers (from a PING or a ANNOUNCE_NEW_MESSAGE) that some messages were acked without its consensus, he'll broadcast a PULL_OLD_MESSAGES with info regarding 
- which one was his last acked message and related to which epoch
- until which message of which epoch he needs to retrieve messages

A broker whith all the messages needed will wait a timeout and then broadcast the answer. If someone answers before him, he'll avoid resending the info. By doing so, we avoid broadcasting a lot of messages containing the same info.
Every broker must answer the PING message directly to the leader in order to make him know about his existance and last acked message

---

## Timeouts
To handle the complexity of reaching distributed consensus using broadcast-based unreliable communication, it is very important to choose timeouts wisely to avoid eccessive overhead and ensure a maximum delay for every possible scenario (to guarantee availability). All the timeouts should be long enough to make standard network latency not relevant. The following timeouts are introduced in ascending order:
1) **Leader-Broker ping interval** it represents the delay between two consecutives PING messages from the leader to all the brokers connected to the LAN network. It should be short enough to make the system responsive and to rapidly integrate new brokers, but also long enough to avoid eccessive overhead. **Chosen value: 0.5 seconds**.
2) **Dead Leader Timeout** it represent the maximum time that a broker waits after starting new elections if it doesn't receive any PING message from the leader of the current epoch. It should be long enough to avoid new elections for sporadic communication errors and different between every broker to avoid conflicting elections scenarios. **Chosen value: rand(min=2.6, max=6) seconds**.
3) **Send old messages Timeout** its a random bounded delay that a broker with all the info requested waits before broadcasting the answer to avoid eccessive LAN congestion. It should be short enough to guarantee the system responsiveness and different between different brokers. **Chosen value: rand(min=0, max=1) seconds**.
4) **Pull old messages again** in case the PULL_OLD_MESSAGES is lost, we need a mechanism that ask again the same data to the LAN network. It should be long enough to guarantee that all the brokers had the possibility to answer, and short enough to keep the system responsive. **Chosen value: 1.5 seconds**.

---

## Client messages
When a broker receives a new message from a client, it forwards it to the current leader with a NEW_MESSAGE_REQUEST. When the leader receives it, it adds the request into a queue of incoming messages and broadcast a ANNOUNCE_NEW_MESSAGE into the LAN network. Since every broker will just store the message and reply with an ANNOUNCE_ACK, there's no need for commit-specific messages. A broker can ACK a new message only if he already acknowledged all the previous ones. If this is not the case, it'll retrieve them broadcasting a PULL_OLD_MESSAGES request and waits until it'll receives them. After the leader receives an acknowledgement from the majority of the brokers, it will consider the message permanently stored into the distributed network and it will broadcast a BROADCAST_MESSAGE to the broker's network. After a broker receives a BROADCAST_MESSAGE from the leader, it sends it to all the clients that are connected with him.

---

## Causal relationship
To ensure that every broker will send all the messages to every client connected in the same order, we need to implement a causal-order relationship between messages in the network. Since every message needs to be announced by the Leader, we can implement it simply by assigning to every new message requests a numeric and incremental ID. By doing so, every broker will then know if it's missing some messages and it will avoid sending messages in the wrong order.  
Different epochs will also be identified using a numeric and incremental ID.

---

## Handled faults
- **Crash of the current leader** solved using timeouts and new election logic
- **Crash of a normal broker** all the clients connected to it needs to connect to another broker and eventually ask for the messages to be resent
- **Crash of a client** it is not a considered problem
- **Lost messages in p2p communication** solved using TCP and timeouts
- **Lost messages in broadcast communication** solved using timeouts and re-broadcasting the same message
- **Causal-order relationship** implemented by the current leader using a centralized approach
- **Multiple elections started at the same time** solved with majority and ascending epochs
