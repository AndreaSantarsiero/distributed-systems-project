# Docker Deployment (Client + Broker)

This repository uses a **multi-stage Docker** approach to produce two images:

- `replicated-chat-client:latest` → client executable
- `replicated-chat-broker:latest` → broker executable

The key idea is:

1. **One image per role (client/broker)**
2. **Multiple running containers** based on that image
3. Containers communicate using a **Macvlan network**, which assigns a real, distinct IP address from your physical LAN to each container. This solves port conflicts and allows native UDP broadcasts to work seamlessly across multiple PCs or multiple containers on the same PC.

---

## 1) Build the images (once per PC)

Move into the project folder and run:

```bash
./build_images.sh
```

This will create:

- `replicated-chat-client:latest`
- `replicated-chat-broker:latest`

---

## 2) Prepare Macvlan Network (Once per PC)

Before starting the containers, you need to create a **Macvlan network** to bridge Docker with your physical network interface.
Identify your physical network interface (e.g., `eth0`, `wlan0`), your subnet, and your gateway using `ip a` and `ip route`.

For example, if your LAN is `192.168.1.0/24`, the gateway is `192.168.1.1`, and your interface is `eth0`, run:

```bash
docker network create -d macvlan \
  --subnet=192.168.1.0/24 \
  --gateway=192.168.1.1 \
  -o parent=eth0 \
  chat_macvlan
```

---

## 3) Run the broker

To simplify running brokers without having to remember long commands, you can use the provided `run_broker.sh` script. You must assign a unique, free IP on your LAN for each container.

```bash
./run_broker.sh <IP_ADDRESS> <CONTAINER_NAME> [BROADCAST_ADDRESS]
```

**Example - Running multiple brokers on the same (or different) PC:**

Terminal 1:
```bash
./run_broker.sh 192.168.1.201 broker01 192.168.1.255
```

Terminal 2 *(on the same PC, using a completely separate IP!)*:
```bash
./run_broker.sh 192.168.1.202 broker02 192.168.1.255
```

This script automatically sets the container to use the `chat_macvlan` network, assigns the specified IP, and passes the correct broadcast parameters to the isolated broker environment on port 5000.

---

## 4) Run the client

To simplify running clients, you can use the provided `run_client.sh` script. You must assign a unique, free IP on your LAN for each client container.

```bash
./run_client.sh <IP_ADDRESS> <CONTAINER_NAME> <BROKER_IP> <USERNAME>
```

**Example:**

```bash
./run_client.sh 192.168.1.203 client01 192.168.1.201 alice
```

This script automatically sets the container to use the `chat_macvlan` network, assigns the specified IP, and connects to the given broker IP.

---

## 5) Running on multiple PCs

1. Install Docker on each PC
2. Clone the repository
3. Run `./build_images.sh` on each PC
4. Create the `chat_macvlan` network on each PC using the exact same subnet parameters, specifying the correct `parent` interface (like `wlan0` or `enp3s0`) appropriate for each host.
5. Launch brokers and clients using unique LAN IPs!
