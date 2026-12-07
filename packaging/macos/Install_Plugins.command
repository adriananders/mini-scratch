#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Double-click installer for MiniScratch macOS Standalone Apps & Audio Plugins (VST3 + AU).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

echo "================================================================"
echo "  MiniScratch macOS Installer (GlitchyGloomy)"
echo "================================================================"
echo ""
echo "Choose installation scope:"
echo "  1) Current user only (~/Applications and ~/Library/Audio/Plug-Ins) [No password required]"
echo "  2) System-wide (/Applications and /Library/Audio/Plug-Ins) [Requires admin password]"
echo ""
read -r -p "Select [1/2] (default: 1): " CHOICE
CHOICE="${CHOICE:-1}"

if [[ "${CHOICE}" == "2" ]]; then
    APP_DIR="/Applications"
    VST3_DIR="/Library/Audio/Plug-Ins/VST3"
    AU_DIR="/Library/Audio/Plug-Ins/Components"
    SUDO_CMD=(sudo)
else
    APP_DIR="${HOME}/Applications"
    VST3_DIR="${HOME}/Library/Audio/Plug-Ins/VST3"
    AU_DIR="${HOME}/Library/Audio/Plug-Ins/Components"
    SUDO_CMD=()
fi

"${SUDO_CMD[@]}" mkdir -p "${APP_DIR}" "${VST3_DIR}" "${AU_DIR}"

install_bundle() {
    local src="$1"
    local dst_dir="$2"
    local name
    name="$(basename "${src}")"
    if [[ -d "${src}" ]]; then
        echo "  -> Installing ${name} to ${dst_dir}/"
        "${SUDO_CMD[@]}" rm -rf "${dst_dir:?}/${name}"
        "${SUDO_CMD[@]}" ditto "${src}" "${dst_dir}/${name}"
    fi
}

install_bundle "${SCRIPT_DIR}/MiniScratch.app" "${APP_DIR}"
install_bundle "${SCRIPT_DIR}/MiniScratch MIDI Bridge.app" "${APP_DIR}"
install_bundle "${SCRIPT_DIR}/MiniScratch.vst3" "${VST3_DIR}"
install_bundle "${SCRIPT_DIR}/MiniScratch MIDI Bridge.vst3" "${VST3_DIR}"
install_bundle "${SCRIPT_DIR}/MiniScratch.component" "${AU_DIR}"
install_bundle "${SCRIPT_DIR}/MiniScratch MIDI Bridge.component" "${AU_DIR}"

# Flush macOS AudioComponent cache so Logic Pro / MainStage / Ableton see updated AUs immediately
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo ""
echo "Installation complete!"
echo "  Standalone Apps: ${APP_DIR}"
echo "  VST3 Plugins:    ${VST3_DIR}"
echo "  AU Plugins:      ${AU_DIR}"
echo ""
echo "Tip: Rescan plugins in your DAW (Logic Pro, Ableton Live, REAPER, etc.)."
