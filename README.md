# Replicated Chat Infrastructure - Distributed Systems project

A fault-tolerant, distributed chat system designed for reliability, guarantees each broker will see the same order of operations

## Project Overview
This project implements a distributed chat infrastructure where multiple **Brokers** connected via LAN replicate the system state. The architecture leverages link-layer broadcast for inter-broker communication while serving **Clients** over the Internet.

### Key Features
* **Total Ordering via Consensus:** Implements a custom RAFT-like consensus protocol where a Leader ensures all clients receive messages in the same consistent, total order.
* **Fault Tolerance:** Designed to handle broker crashes and network failures through automatic Leader Election and network quiescence (requiring a quorum of n/2 + 1 brokers). Network partitions are not supported.
* **LAN Optimization:** Exploits link-layer broadcast (UDP) for efficient broker discovery, elections, and state synchronization.
* **Replicated State Machine:** Brokers maintain a consistent, replicated log of all chat messages and network topology changes (joins/leaves).

---

## Project Structure
* `src/client`: Implementation of the chat client application.
* `src/broker`: Implementation of the broker (server) nodes and consensus state machine.
* `src/common`: Shared logic, including protocol definitions, serialization, and log entry structures.
* `docs`: Project specifications and official requirements.

---

## Technical Constraints
* **Language:** C++23
* **Networking:** Boost.Asio (UDP/IP)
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

> **Note:** For instructions on how to actually deploy and test the network using Macvlan and external clients, please refer to [Docker.md](Docker.md).

---

## TODO list
1. [santa] aggiornare il broker state diagram
2. [tutti] finire di fixare i bug nel codice
3. [tutti] assicurarsi che BROKER_PROTOCOL.md e CLIENT_PROTOCOL.md siano allienati al codice
4. [tutti] vederci all'uni per una demo su più pc (target week: 11-15 maggio)
5. [tutti] creare documentazione di base per la presentazione (diagrammi di flusso, rappresentazione della rete ecc..)
6. [tutti] scrivere a Cugola per:
    - fissare la data della presentazione (target week: 18-22 maggio)
    - capire meglio cosa si aspetta durante la presentazione, che doc preparare ecc..
    - capire quali scenari vorrebbe vedere nella demo (se possibile, con la scusa di ottimizzare i tempi)
