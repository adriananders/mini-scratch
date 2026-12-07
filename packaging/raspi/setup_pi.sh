#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Turnkey Raspberry Pi OS (64-bit / 32-bit) source build & headless service setup for MiniScratch.
set -euo pipefail

echo "=== Installing Raspberry Pi Headless Build & RT Audio Dependencies ==="
sudo apt-get update
sudo apt-get install -y \
  build-essential cmake ninja-build git pkg-config \
  libasound2-dev libudev-dev

echo "=== Building miniscratchd (Zero-X11 Headless Release) ==="
cmake -B build-raspi -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DMINISCRATCH_HEADLESS=ON \
  -DMINISCRATCH_BUILD_TESTS=OFF
cmake --build build-raspi --target miniscratchd miniscratch_probe -j"$(nproc)"

echo "=== Provisioning miniscratch System User & Directories ==="
if ! id -u miniscratch >/dev/null 2>&1; then
  sudo useradd --system --no-create-home --home-dir /var/lib/miniscratch \
    --shell /usr/sbin/nologin --groups audio,plugdev,input miniscratch || \
  sudo useradd --system --no-create-home --home-dir /var/lib/miniscratch \
    --shell /usr/sbin/nologin --groups audio miniscratch
fi
sudo mkdir -p /media/usb /var/lib/miniscratch
sudo chown -R miniscratch:audio /media/usb /var/lib/miniscratch
sudo chmod 2775 /media/usb /var/lib/miniscratch
if [[ ! -f /media/usb/miniscratch.json ]]; then
  sudo install -m 0664 -o miniscratch -g audio packaging/raspi/miniscratch.default.json /media/usb/miniscratch.json
fi

echo "=== Installing Binary, udev Rules, RT Limits, and systemd Service ==="
sudo install -m 0755 build-raspi/miniscratchd_artefacts/Release/miniscratchd /usr/local/bin/miniscratchd
sudo install -m 0755 build-raspi/miniscratch_probe_artefacts/Release/miniscratch_probe /usr/local/bin/miniscratch_probe
sudo install -m 0644 packaging/raspi/99-mixtrack-go.rules /etc/udev/rules.d/99-mixtrack-go.rules
sudo install -m 0644 packaging/raspi/99-miniscratch-rt.conf /etc/security/limits.d/99-miniscratch-rt.conf
sudo install -m 0644 packaging/raspi/miniscratchd.service /etc/systemd/system/miniscratchd.service

sudo usermod -aG audio "${USER}" || true
sudo udevadm control --reload-rules
sudo udevadm trigger
sudo systemctl daemon-reload
sudo systemctl enable miniscratchd.service

echo "=== Done! Reboot or run: sudo systemctl start miniscratchd ==="
echo "Web Companion UI: http://$(hostname).local:8080"
