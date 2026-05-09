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

## TODO list
1. [santa] provare a runnare una rete di broker su più pc diversi
2. [santa] provare a connettere un client ad un broker fuori dalla broker LAN
3. [santa] aggiornare il broker state diagram
4. [tutti] finire di fixare i bug nel codice
5. [tutti] assicurarsi che BROKER_PROTOCOL.md e CLIENT_PROTOCOL.md siano allienati al codice
6. [tutti] vederci all'uni per una demo su più pc (target week: 11-15 maggio)
7. [tutti] creare documentazione di base per la presentazione (diagrammi di flusso, rappresentazione della rete ecc..)
8. [tutti] scrivere a Cugola per:
    - fissare la data della presentazione (target week: 18-22 maggio)
    - capire meglio cosa si aspetta durante la presentazione, che doc preparare ecc..
    - capire quali scenari vorrebbe vedere nella demo (se possibile, con la scusa di ottimizzare i tempi)
