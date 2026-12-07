#!/usr/bin/env bash
# Build Zero-X11 Headless Appliance targets (miniscratchd + miniscratch_probe)
set -euo pipefail

CONFIG="${1:-Release}"
BUILD_DIR="${2:-build-headless}"

cmake -B "${BUILD_DIR}" -G Ninja \
  -DCMAKE_BUILD_TYPE="${CONFIG}" \
  -DMINISCRATCH_HEADLESS=ON \
  -DMINISCRATCH_BUILD_TESTS=OFF \
  -DMINISCRATCH_BUILD_TOOLS=ON

cmake --build "${BUILD_DIR}" --target miniscratchd miniscratch_probe --parallel
echo "=== Headless Build Complete (${BUILD_DIR}) ==="
