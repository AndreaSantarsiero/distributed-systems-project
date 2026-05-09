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

---

## 6) Connecting Clients from outside the broker LAN

The broker architecture is designed to act as a gateway/proxy. This means a broker can be connected to the main LAN (for broker-to-broker consensus) while simultaneously listening on a completely different network (like a VPN or a secondary Docker bridge) for external clients. External clients do not need to be on the LAN; the broker will securely route their requests.

To simulate this "External Network" scenario locally, you can follow these steps:

1. **Create a secondary Docker network**
   Create a standard Docker bridge network (let's call it `local_network`) to simulate an isolated network:
   ```bash
   docker network create local_network
   ```

2. **Connect the secondary network to a running broker**
   Assuming you already have a broker running on the main LAN (e.g., named `broker01`), you can attach it to the new network on the fly:
   ```bash
   docker network connect local_network broker01
   ```

3. **Get the broker's IP address on the new network**
   Inspect the broker container to find out what IP Docker assigned it on `local_network`. This is the IP external clients will use to connect.
   ```bash
   docker inspect -f '{{ .NetworkSettings.Networks.local_network.IPAddress }}' broker01
   ```
   *(e.g., it might output `172.18.0.2`)*

4. **Run the client on the new network**
   Launch a client container, but force it to use `local_network` instead of the default LAN. We can achieve this by adjusting the run_client.sh script. Provide a unique IP for the client within the `local_network` subnet, and use the broker's `local_network` IP you retrieved in the previous step:
   ```bash
   ./run_client.sh 172.18.0.3 client_ext 172.18.0.2 alice
   ```

Alice is now connected to the chat from a completely isolated network, and her messages will flawlessly reach all brokers via her proxy `broker01`!
