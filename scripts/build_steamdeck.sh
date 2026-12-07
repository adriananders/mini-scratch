#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build & package the native Steam Deck Linux (x86_64) MiniScratch Standalone binary.
#
# Usage:
#   ./scripts/build_steamdeck.sh           # Native Linux x86_64 (Distrobox / Ubuntu / Arch / CI)
#   ./scripts/build_steamdeck.sh --docker  # Build from macOS / Windows / SteamOS inside Ubuntu 22.04 container
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build-steamdeck"
DIST_NAME="MiniScratch-SteamDeck-x86_64"
STAGE_DIR="$ROOT_DIR/dist/$DIST_NAME"
TARBALL="$ROOT_DIR/dist/${DIST_NAME}.tar.gz"

if [[ "${1:-}" == "--docker" ]]; then
    if ! command -v docker >/dev/null 2>&1; then
        echo "[ERROR] docker is not installed or not in PATH." >&2
        exit 1
    fi
    IMAGE_TAG="miniscratch-steamdeck-builder:ubuntu22"
    echo "[SteamDeck] Building Linux x86_64 builder image ($IMAGE_TAG)..."
    docker build --platform linux/amd64 \
        -f "$ROOT_DIR/packaging/steamdeck/Dockerfile.steamdeck" \
        -t "$IMAGE_TAG" \
        "$ROOT_DIR"
    echo "[SteamDeck] Compiling native Steam Deck ELF binary inside container..."
    docker run --rm --platform linux/amd64 \
        -v "$ROOT_DIR:/workspace" \
        -w /workspace \
        "$IMAGE_TAG" \
        bash ./scripts/build_steamdeck.sh
    exit 0
fi

if [[ "$(uname -s)" != "Linux" ]]; then
    echo "[ERROR] Native Steam Deck builds require Linux x86_64 (or pass --docker on macOS/Windows)." >&2
    exit 1
fi

echo "[SteamDeck] Configuring CMake (Release, native Linux GUI Standalone + ALSA/PipeWire)..."
cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DMINISCRATCH_STEAMDECK=ON \
    -DMINISCRATCH_HEADLESS=OFF \
    -DMINISCRATCH_BUILD_PLUGIN=ON \
    -DMINISCRATCH_BUILD_BRIDGE=OFF \
    -DMINISCRATCH_BUILD_TOOLS=ON \
    -DMINISCRATCH_BUILD_TESTS=ON \
    -DMINISCRATCH_ENABLE_HID=ON

echo "[SteamDeck] Compiling MiniScratch (Steam Deck Standalone + Probe + Tests)..."
cmake --build "$BUILD_DIR" --parallel

echo "[SteamDeck] Running Catch2 test suite..."
ctest --test-dir "$BUILD_DIR" --output-on-failure

BIN_PATH="$BUILD_DIR/MiniScratch_artefacts/Release/Standalone/MiniScratch"
if [[ ! -f "$BIN_PATH" ]]; then
    BIN_PATH="$BUILD_DIR/MiniScratch_artefacts/Standalone/MiniScratch"
fi
if [[ ! -f "$BIN_PATH" ]]; then
    echo "[ERROR] Compiled MiniScratch binary not found under $BUILD_DIR!" >&2
    exit 1
fi

echo "[SteamDeck] Runtime shared library audit (ldd):"
ldd "$BIN_PATH" || true

echo "[SteamDeck] Staging portable Steam Deck bundle -> $STAGE_DIR"
rm -rf "$STAGE_DIR"
mkdir -p "$STAGE_DIR"

install -m 0755 "$BIN_PATH" "$STAGE_DIR/MiniScratch"
install -m 0755 "$ROOT_DIR/packaging/steamdeck/launch_steamdeck.sh" "$STAGE_DIR/launch_steamdeck.sh"
install -m 0755 "$ROOT_DIR/packaging/steamdeck/install_steamdeck.sh" "$STAGE_DIR/install_steamdeck.sh"
install -m 0755 "$ROOT_DIR/packaging/steamdeck/register_steam_shortcut.py" "$STAGE_DIR/register_steam_shortcut.py"
install -m 0644 "$ROOT_DIR/packaging/steamdeck/miniscratch.svg" "$STAGE_DIR/miniscratch.svg"
install -m 0644 "$ROOT_DIR/assets/icons/miniscratch_icon_512.png" "$STAGE_DIR/miniscratch_icon.png"
install -m 0644 "$ROOT_DIR/assets/icons/miniscratch_icon_256.png" "$STAGE_DIR/miniscratch_icon_256.png"
install -m 0644 "$ROOT_DIR/assets/icons/miniscratch_icon_128.png" "$STAGE_DIR/miniscratch_icon_128.png"
install -m 0644 "$ROOT_DIR/packaging/steamdeck/miniscratch.desktop" "$STAGE_DIR/miniscratch.desktop"

PROBE_BIN="$BUILD_DIR/miniscratch_probe_artefacts/Release/miniscratch_probe"
if [[ -f "$PROBE_BIN" ]]; then
    install -m 0755 "$PROBE_BIN" "$STAGE_DIR/miniscratch_probe"
fi

install -m 0644 "$ROOT_DIR/LICENSE" "$STAGE_DIR/LICENSE"
install -m 0644 "$ROOT_DIR/README.md" "$STAGE_DIR/README.md"
if [[ -f "$ROOT_DIR/docs/USER_GUIDE.md" ]]; then
    install -m 0644 "$ROOT_DIR/docs/USER_GUIDE.md" "$STAGE_DIR/USER_GUIDE.md"
fi

tar -czf "$TARBALL" -C "$ROOT_DIR/dist" "$DIST_NAME"
echo ""
echo "[SteamDeck] Ready! Portable tarball created at:"
echo "  $TARBALL"
echo "Copy to your Steam Deck, extract, and run: ./install_steamdeck.sh"
