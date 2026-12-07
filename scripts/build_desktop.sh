#!/usr/bin/env bash
# Build macOS / Linux Desktop targets (Standalone, VST3, AU [macOS], MIDI Bridge, Probe, Headless, Tests)
set -euo pipefail

CONFIG="${1:-Release}"
BUILD_DIR="${2:-build}"

cmake -B "${BUILD_DIR}" -G Ninja \
  -DCMAKE_BUILD_TYPE="${CONFIG}" \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
  -DMINISCRATCH_BUILD_TESTS=ON \
  -DMINISCRATCH_BUILD_TOOLS=ON

cmake --build "${BUILD_DIR}" --parallel

echo "=== Running Catch2 Test Suite ==="
ctest --test-dir "${BUILD_DIR}" --output-on-failure

echo "=== Desktop Build Complete (${BUILD_DIR}) ==="
