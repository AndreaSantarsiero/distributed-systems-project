#!/usr/bin/env bash
set -euo pipefail

# Build Docker images for this project:
# - client image
# - broker image
# - test image

IMAGE_PREFIX="replicated-chat"
CLIENT_TAG="${IMAGE_PREFIX}-client:latest"
BROKER_TAG="${IMAGE_PREFIX}-broker:latest"
TEST_TAG="${IMAGE_PREFIX}-test:latest"
COVERAGE_TAG="${IMAGE_PREFIX}-coverage:latest"

echo "Building client image: ${CLIENT_TAG}"
docker build --target client -t "${CLIENT_TAG}" .

echo "Building broker image: ${BROKER_TAG}"
docker build --target broker -t "${BROKER_TAG}" .

echo "Building test image: ${TEST_TAG}"
docker build --target test -t "${TEST_TAG}" .

# echo "Building coverage image: ${COVERAGE_TAG}"
# docker build --target coverage -t "${COVERAGE_TAG}" .

echo ""
echo "Built images:"
echo "  ${CLIENT_TAG}"
echo "  ${BROKER_TAG}"
echo "  ${TEST_TAG}"
# echo "  ${COVERAGE_TAG}"
echo ""
echo "Run tests with:"
echo "  docker run --rm ${TEST_TAG}"
# echo "Run coverage report with:"
# echo "  docker run --rm ${COVERAGE_TAG}"
