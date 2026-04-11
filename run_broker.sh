#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -lt 2 ]; then
    echo "Usage: $0 <IP_ADDRESS> <CONTAINER_NAME> [BROADCAST_ADDRESS]"
    echo "Example: $0 192.168.1.201 broker01 192.168.1.255"
    echo ""
    echo "Note: Make sure to create the macvlan network 'chat_macvlan' before running this script."
    echo "See Docker.md for instructions."
    exit 1
fi

IP=$1
NAME=$2
BROADCAST=${3:-255.255.255.255}
PORT=5000
NETWORK="chat_macvlan"

echo "Starting broker '$NAME' on IP $IP..."
echo "Broadcasting to $BROADCAST:$PORT on network $NETWORK"

docker run --rm -it \
  --network "$NETWORK" \
  --ip "$IP" \
  --name "$NAME" \
  replicated-chat-broker:latest \
  0.0.0.0 "$PORT" "$BROADCAST" "$PORT"
