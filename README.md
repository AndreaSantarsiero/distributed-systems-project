# Replicated Chat Infrastructure - Distributed Systems project

A fault-tolerant, distributed chat system designed for reliability, guarantees each broker will see the same order of operations

## Project Overview
This project implements a distributed chat infrastructure where multiple **Brokers** connected via LAN replicate the system state. The architecture leverages link-layer broadcast for inter-broker communication while serving **Clients** over the Internet.

### Key Features
* **Total & Causal Ordering:** Ensures all clients receive messages in the same consistent order, respecting causal relationships.
* **Fault Tolerance:** Designed to handle client and broker failures (excluding network partitions).
* **LAN Optimization:** Exploits link-layer broadcast for efficient broker synchronization.
* **Decentralized:** No message storage on brokers; real-time delivery focus.

---

## Project Structure
* `src/client`: Implementation of the chat client application.
* `src/broker`: Implementation of the broker (server) nodes.
* `src/common`: Shared logic, including networking wrappers and causal ordering algorithms (e.g., Vector Clocks).
* `docs`: Project specifications and official requirements.

---

## Technical Constraints
* **Language:** C++23
* **Networking:** Pure Sockets (TCP/UDP) or RMI (as per project rules).
* **Build System:** CMake 4.2

---

## How to Build with Docker
1. Build Docker images
    ```bash
    ./build_images.sh
    ```

2. Run test docker image
    ```bash
    docker run --rm replicated-chat-test:latest
    ```

3. Run coverage docker image
    ```bash
    docker run --rm replicated-chat-coverage:latest
    ```



---

## Fix da sistemare
1. [scura] elezioni leader falliscono dopo averlo killato più di una volta (faccio partire 4 broker, killo il leader, aspetto che finiscono le elezioni, riaccendo il quarto, rikillo il leader e così via..)
2. [scura] fixare loop Voter - Candidate "yelding election"1
3. [igna] client non aggiorna disconnected quando il broker crasha e continua a inviare messaggi sulla rete
4. [igna] sistemare ping client - broker
5. [igna] aggiungere ClientConfig tramite file .env
6. [santa] client non comunica con il broker fuori dalla broker LAN
7. [igna] la rete non committa i messaggi del client
8. [igna] far apparire i propri messaggi a destra nella ui del client
9. [santa] script run_client.sh più capire come gestire più reti sullo stesso broker tramite docker
10. [santa] provare a runnare una rete di broker su più pc diversi
11. [santa] aggiornare il broker state diagram
12. [santa] capire quale documentazione portare all'orale
