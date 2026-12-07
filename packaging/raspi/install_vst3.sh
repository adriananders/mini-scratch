#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Installs Raspberry Pi (arm64) MiniScratch VST3 plugins for REAPER, Ardour, Carla, Waveform, etc.
#
# Usage:
#   ./install_vst3.sh           # Install for current user (~/.vst3)
#   ./install_vst3.sh --system  # Install system-wide (/usr/lib/vst3, requires sudo)
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

if [[ "${1:-}" == "--system" ]]; then
    DEST="/usr/lib/vst3"
    SUDO_CMD=(sudo)
else
    DEST="${HOME}/.vst3"
    SUDO_CMD=()
fi

"${SUDO_CMD[@]}" mkdir -p "${DEST}"

for plugin in "MiniScratch.vst3" "MiniScratch MIDI Bridge.vst3"; do
    if [[ -d "${SCRIPT_DIR}/${plugin}" ]]; then
        echo "  -> Installing ${plugin} -> ${DEST}/${plugin}"
        "${SUDO_CMD[@]}" rm -rf "${DEST:?}/${plugin}"
        "${SUDO_CMD[@]}" cp -a "${SCRIPT_DIR}/${plugin}" "${DEST}/"
    fi
done

echo ""
echo "Raspberry Pi ARM64 VST3 installation complete (${DEST})!"
echo "Rescan VST3 plugins in your DAW (REAPER, Ardour, Carla, Bitwig, etc.)."
