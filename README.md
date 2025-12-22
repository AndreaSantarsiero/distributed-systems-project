# Replicated Chat Infrastructure - Diatributed Systems project

A fault-tolerant, distributed chat system designed for reliability and causal message ordering.

## Project Overview
This project implements a distributed chat infrastructure where multiple **Brokers** connected via LAN replicate the system state. The architecture leverages link-layer broadcast for inter-broker communication while serving **Clients** over the Internet.

### Key Features
* **Total & Causal Ordering:** Ensures all clients receive messages in the same consistent order, respecting causal relationships.
* **Fault Tolerance:** Designed to handle client and broker failures (excluding network partitions).
* **LAN Optimization:** Exploits link-layer broadcast for efficient broker synchronization.
* **Decentralized:** No message storage on brokers; real-time delivery focus.

## Project Structure
* `src/client`: Implementation of the chat client application.
* `src/server`: Implementation of the broker (server) nodes.
* `src/common`: Shared logic, including networking wrappers and causal ordering algorithms (e.g., Vector Clocks).
* `docs`: Project specifications and official requirements.

## Technical Constraints
* **Language:** C++17
* **Networking:** Pure Sockets (TCP/UDP) or RMI (as per project rules).
* **Build System:** CMake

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
