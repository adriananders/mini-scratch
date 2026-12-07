#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Installs prebuilt Raspberry Pi (arm64) MiniScratch Standalone GUI, MIDI Bridge,
# miniscratchd headless RT daemon, miniscratch_probe CLI, udev rules, and systemd service.
#
# Usage:
#   ./install_raspi.sh              # Install everything & enable miniscratchd boot service
#   ./install_raspi.sh --no-service # Install binaries & desktop entries without enabling boot daemon
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ENABLE_SERVICE=1
if [[ "${1:-}" == "--no-service" ]]; then
    ENABLE_SERVICE=0
fi

echo "=== Installing MiniScratch ARM64 Binaries to /usr/local/bin ==="
sudo install -m 0755 "${SCRIPT_DIR}/bin/MiniScratch" "/usr/local/bin/MiniScratch"
sudo install -m 0755 "${SCRIPT_DIR}/bin/MiniScratch MIDI Bridge" "/usr/local/bin/MiniScratch MIDI Bridge"
sudo install -m 0755 "${SCRIPT_DIR}/bin/miniscratchd" "/usr/local/bin/miniscratchd"
sudo install -m 0755 "${SCRIPT_DIR}/bin/miniscratch_probe" "/usr/local/bin/miniscratch_probe"

echo "=== Installing Desktop Icons & Launchers ==="
sudo mkdir -p /usr/share/icons/hicolor/512x512/apps /usr/share/applications
if [[ -f "${SCRIPT_DIR}/share/miniscratch.png" ]]; then
    sudo install -m 0644 "${SCRIPT_DIR}/share/miniscratch.png" /usr/share/icons/hicolor/512x512/apps/miniscratch.png
fi

sudo tee /usr/share/applications/miniscratch.desktop >/dev/null <<'EOF'
[Desktop Entry]
Type=Application
Name=MiniScratch
Comment=Portablism & DAW-Recordable Scratch Instrument (GlitchyGloomy)
Exec=/usr/local/bin/MiniScratch
Icon=miniscratch
Terminal=false
Categories=AudioVideo;Audio;Music;
EOF

sudo tee /usr/share/applications/miniscratch-midi-bridge.desktop >/dev/null <<'EOF'
[Desktop Entry]
Type=Application
Name=MiniScratch MIDI Bridge
Comment=Numark MixTrack Go Canonical MIDI Bridge
Exec="/usr/local/bin/MiniScratch MIDI Bridge"
Icon=miniscratch
Terminal=false
Categories=AudioVideo;Audio;Music;
EOF

echo "=== Installing udev Hardware Rules & RT Audio Limits ==="
sudo install -m 0644 "${SCRIPT_DIR}/system/99-mixtrack-go.rules" /etc/udev/rules.d/99-mixtrack-go.rules
sudo install -m 0644 "${SCRIPT_DIR}/system/99-miniscratch-rt.conf" /etc/security/limits.d/99-miniscratch-rt.conf
sudo usermod -aG audio "${USER}" || true
sudo udevadm control --reload-rules || true
sudo udevadm trigger || true

if [[ "${ENABLE_SERVICE}" -eq 1 ]]; then
    echo "=== Provisioning miniscratch User & Enabling Headless RT Daemon ==="
    if ! id -u miniscratch >/dev/null 2>&1; then
        sudo useradd --system --no-create-home --home-dir /var/lib/miniscratch \
            --shell /usr/sbin/nologin --groups audio,plugdev,input miniscratch || \
        sudo useradd --system --no-create-home --home-dir /var/lib/miniscratch \
            --shell /usr/sbin/nologin --groups audio miniscratch
    fi
    sudo mkdir -p /media/usb /var/lib/miniscratch
    sudo chown -R miniscratch:audio /media/usb /var/lib/miniscratch
    sudo chmod 2775 /media/usb /var/lib/miniscratch
    if [[ ! -f /media/usb/miniscratch.json && -f "${SCRIPT_DIR}/system/miniscratch.default.json" ]]; then
        sudo install -m 0664 -o miniscratch -g audio "${SCRIPT_DIR}/system/miniscratch.default.json" /media/usb/miniscratch.json
    fi
    sudo install -m 0644 "${SCRIPT_DIR}/system/miniscratchd.service" /etc/systemd/system/miniscratchd.service
    sudo systemctl daemon-reload
    sudo systemctl enable miniscratchd.service
    echo ""
    echo "Headless daemon enabled! Start now with: sudo systemctl start miniscratchd"
    echo "Web Companion UI: http://$(hostname).local:8080"
fi

echo ""
echo "=== MiniScratch Raspberry Pi Installation Complete ==="
echo "  Standalone GUI: /usr/local/bin/MiniScratch"
echo "  MIDI Bridge:    /usr/local/bin/MiniScratch MIDI Bridge"
echo "  Headless CLI:   /usr/local/bin/miniscratchd"
echo "  Hardware Probe: /usr/local/bin/miniscratch_probe"
