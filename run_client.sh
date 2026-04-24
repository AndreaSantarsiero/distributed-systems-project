#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -lt 4 ]; then
    echo "Usage: $0 <IP_ADDRESS> <CONTAINER_NAME> <BROKER_IP> <USERNAME>"
    echo "Example: $0 192.168.1.203 client01 192.168.1.201 alice"
    echo ""
    echo "Note: Make sure to create the macvlan network 'chat_macvlan' before running this script."
    echo "See Docker.md for instructions."
    exit 1
fi

IP=$1
NAME=$2
BROKER_IP=$3
USERNAME=$4
CLIENT_PORT=6000
BROKER_PORT=5000
NETWORK="chat_macvlan"

echo "Starting client '$NAME' as '$USERNAME' on IP $IP..."
echo "Connecting to broker at $BROKER_IP:$BROKER_PORT on network $NETWORK"

ENV_ARG=""
if [ -f ".env" ]; then
  ENV_ARG="--env-file .env"
fi

docker run -it --rm \
  $ENV_ARG \
  --network "$NETWORK" \
  --ip "$IP" \
  --name "$NAME" \
  replicated-chat-client:latest \
  "$IP" "$CLIENT_PORT" "$BROKER_IP" "$BROKER_PORT" "$USERNAME"