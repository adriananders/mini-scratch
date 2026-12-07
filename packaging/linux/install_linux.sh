#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Installs MiniScratch Linux Desktop Standalone Apps, VST3 Plugins, CLI tools, and optional udev rules.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN_DIR="${HOME}/.local/bin"
VST3_DIR="${HOME}/.vst3"
APP_DIR="${HOME}/.local/share/applications"
ICON_DIR="${HOME}/.local/share/icons/hicolor/512x512/apps"

mkdir -p "${BIN_DIR}" "${VST3_DIR}" "${APP_DIR}" "${ICON_DIR}"

echo "=== Installing MiniScratch Standalone & CLI binaries to ${BIN_DIR} ==="
install -m 0755 "${SCRIPT_DIR}/bin/MiniScratch" "${BIN_DIR}/MiniScratch"
install -m 0755 "${SCRIPT_DIR}/bin/MiniScratch MIDI Bridge" "${BIN_DIR}/MiniScratch MIDI Bridge"
install -m 0755 "${SCRIPT_DIR}/bin/miniscratchd" "${BIN_DIR}/miniscratchd"
install -m 0755 "${SCRIPT_DIR}/bin/miniscratch_probe" "${BIN_DIR}/miniscratch_probe"

echo "=== Installing VST3 plugins to ${VST3_DIR} ==="
for plugin in "MiniScratch.vst3" "MiniScratch MIDI Bridge.vst3"; do
    if [[ -d "${SCRIPT_DIR}/vst3/${plugin}" ]]; then
        rm -rf "${VST3_DIR:?}/${plugin}"
        cp -a "${SCRIPT_DIR}/vst3/${plugin}" "${VST3_DIR}/"
    fi
done

if [[ -f "${SCRIPT_DIR}/share/miniscratch.png" ]]; then
    install -m 0644 "${SCRIPT_DIR}/share/miniscratch.png" "${ICON_DIR}/miniscratch.png"
fi

cat > "${APP_DIR}/miniscratch.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=MiniScratch
Comment=Portablism & DAW-Recordable Scratch Instrument (GlitchyGloomy)
Exec="${BIN_DIR}/MiniScratch"
Icon=miniscratch
Terminal=false
Categories=AudioVideo;Audio;Music;
EOF

cat > "${APP_DIR}/miniscratch-midi-bridge.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=MiniScratch MIDI Bridge
Comment=Numark MixTrack Go Canonical MIDI Bridge
Exec="${BIN_DIR}/MiniScratch MIDI Bridge"
Icon=miniscratch
Terminal=false
Categories=AudioVideo;Audio;Music;
EOF

echo ""
echo "=== Linux Desktop Installation Complete! ==="
echo "  Binaries: ${BIN_DIR}"
echo "  VST3:     ${VST3_DIR}"
echo ""
echo "Optional (recommended for USB HID access to Numark MixTrack Go):"
echo "  sudo install -m 0644 \"${SCRIPT_DIR}/udev/99-mixtrack-go.rules\" /etc/udev/rules.d/99-mixtrack-go.rules"
echo "  sudo udevadm control --reload-rules && sudo udevadm trigger"
echo "  sudo usermod -aG audio \"\$USER\""
