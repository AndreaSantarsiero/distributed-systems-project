# Docker Deployment (Client + Broker)

This repository uses a **multi-stage Docker** approach to produce two images:

- `replicated-chat-client:latest` → client executable
- `replicated-chat-broker:latest` → broker executable

The key idea is:

1. **One image per role (client/broker)**
2. **Multiple running containers** based on that image
3. Containers communicate using **`--network host`** (Linux only), so they use the host machine’s network directly and can use local IP/ports.

---

## 1) Build the images (once per host)

Move into the project folder and run:

```bash
./build_images.sh
```

This will create:

- `replicated-chat-client:latest`
- `replicated-chat-broker:latest`

---

## 2) Run the broker

On each PC where you want to run one or more brokers:

```bash
docker run --rm --network host --name broker01 replicated-chat-broker:latest 0.0.0.0 1234 255.255.255.255 1234
```

- `--network host`: the container uses the host’s network
- `--rm`: removes the container when it stops

- `0.0.0.0`: local address
- `1234`: local port
- `255.255.255.255`: broadcast address
- `1234`: broadcast port

If you need to pass parameters (port, IP, etc.), implement argument parsing in the `broker_app` binary and pass them here (e.g. `... replicated-chat-broker:latest --port 3000`).

---

## 3) Run the client

On each PC where you want to run one or more clients:

```bash
docker run -it --rm --network host --name client01 replicated-chat-client:latest
```

- `-it`: interactive + terminal, useful for the UI (FTXUI)
- `--network host`: allows the client to reach the broker via local IP/port

If the client must connect to a specific IP/port, pass arguments or use environment variables (to be implemented in code). Example:

```bash
docker run -it --rm --network host --name client01 replicated-chat-client:latest --broker-ip 192.168.1.10 --broker-port 9000
```

---

## 4) Running on multiple PCs

1. Install Docker on each PC
2. Clone the repository
3. Run `./build_images.sh` on each PC
4. Run brokers and clients as above

> Tip: to avoid port conflicts when running multiple brokers on the same machine, use different ports and pass the correct parameters to the broker.
