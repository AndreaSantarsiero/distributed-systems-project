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
* **Language:** C++20
* **Networking:** Pure Sockets (TCP/UDP) or RMI (as per project rules).
* **Build System:** CMake

---

## How to Build
1. Create a build directory
    ```bash
    mkdir build && cd build
    ```

2. Configure the project
    ```bash
    cmake ..
    ```

3. Compile
    ```bash
    make
    ```



---

## Project structure
- boost asio per gestione eventi asincroni
- implementare protocollo custom sui broker (riadattando RAFT)
- gestione istanze con Docker su tre PC connessi alla stessa rete
- creazione UI carina sul client
- documentazione delle parti più importanti
- identificazione client con username + UUID (fatto in locale all'avvio del client)
- identificazione broker con UUID più IP e Porta della rete LAN

## Implementation
- definire tutte le tipologie di messaggi e dividerli in common e broker-only
- implementare sequenza di discovery e elezione leader
- implemenatre sequenza di consenso distribuito

## Docker containerization
- creazione immagini client e broker
- creazione di n container basati sulla stessa client-image o broker-image
- avviare e stoppare container su richiesta del prof a colloquio


## Message types
1) common
    - **join:** client --> broker
    - **ping:** client <-> broker
    - **send message request:** client --> broker
    - **message notification:** broker --> allClients

2) broker-only
    - **leader discovery:** broker --> allBrokers
    - **leader response:** leader --> broker

    - **start elections:** broker --> allBrokers
    - **vote:** broker -> allBrokers
    - **new leader announcement:** leader --> allBrokers

    - **forward message request:** broker --> leader
    - **add message to log:** leader --> allBrokers
    - **add message ACK:** broker --> leader
    - **message commit request:** leader --> allBrokers
    - **commit ACK:** broker --> leader


## Divisione progetto
- Santa: messaggi + definire logica del protocollo
- Igna: client e broker discovery
- Scura: logica elezioni e macchina a stati
