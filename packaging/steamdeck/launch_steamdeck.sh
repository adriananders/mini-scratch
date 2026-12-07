#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Native SteamOS Gaming Mode & Desktop Mode launcher for MiniScratch.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BINARY="$SCRIPT_DIR/MiniScratch"

if [[ ! -x "$BINARY" ]]; then
    echo "[MiniScratch] Native Linux binary not found at: $BINARY" >&2
    exit 1
fi

# Activate Steam Deck 1280x800 fullscreen touch layout + Gamescope optimization
export MINISCRATCH_STEAMDECK=1

# Request ultra-low-latency 128-sample (2.67 ms) PipeWire quantum for razor scratching
export PIPEWIRE_LATENCY="${PIPEWIRE_LATENCY:-128/48000}"
export PULSE_LATENCY_MSEC="${PULSE_LATENCY_MSEC:-5}"

# Ensure user Virtual Crate & Recordings directories exist under SteamOS persistent $HOME
mkdir -p "$HOME/.local/share/MiniScratch/Recordings"

exec "$BINARY" "$@"
