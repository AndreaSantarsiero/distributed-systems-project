# Client Module

## Assumptions
- No byzantine behavior
- Clients, brokers and network link may fail, but no partitions happen
- Every client can reach at least one broker, and previously knows its address
- Since clients may be connected to different networks, we'll identify them with a UUID (and a username for human readability)
- If the broker connected to the client fails and never recovers, the client will connect to another broker
- Since it could be possible to loose new message requests before they reach the leader, every client should assign an unambiguous id to every message and locally store it until it is sure that the request was permanently accepted by the network

---

## Goal
The goal of the client module is to provide an intuitive and effective user interface that allows the user to interact with the distributed chat network by communicating with a known broker instance.

---

## Initialization
When a new client is initialized, it generates a UUID and asks the user to choose a username. Then, it connects to a known broker and sends a JOIN request. 

---

## Sending messages
