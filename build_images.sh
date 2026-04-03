#!/usr/bin/env bash
set -euo pipefail

# Build Docker images for this project:
# - client image
# - broker image

IMAGE_PREFIX="replicated-chat"
CLIENT_TAG="${IMAGE_PREFIX}-client:latest"
BROKER_TAG="${IMAGE_PREFIX}-broker:latest"

# echo "Building client image: ${CLIENT_TAG}"
# docker build --target client -t "${CLIENT_TAG}" .

echo "Building broker image: ${BROKER_TAG}"
docker build --target broker -t "${BROKER_TAG}" .

echo "Built images:"
# echo "  ${CLIENT_TAG}"
echo "  ${BROKER_TAG}"
