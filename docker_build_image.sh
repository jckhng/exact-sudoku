#!/bin/sh
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
IMAGE="${EXACT_SUDOKU_DOCKER_IMAGE:-exact-sudoku-armhf-build:bullseye}"

docker build \
    --platform linux/arm/v7 \
    -t "$IMAGE" \
    -f "$ROOT/docker/Dockerfile.armhf-bullseye" \
    "$ROOT/docker"

echo "Built Docker image: $IMAGE"
