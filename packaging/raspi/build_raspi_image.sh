#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build the all-in-one flashable Raspberry Pi OS 64-bit disk image (.img.xz)
# ready to write directly to an SD card using Raspberry Pi Imager ("Use custom").
#
# Preinstalls on top of official Raspberry Pi OS Lite 64-bit:
#   - miniscratchd (auto-started RT FIFO prio 90 systemd daemon + Web UI on port 8080)
#   - MiniScratch & MiniScratch MIDI Bridge Standalone binaries (/usr/local/bin)
#   - MiniScratch.vst3 & MiniScratch MIDI Bridge.vst3 ARM64 plugins (/usr/lib/vst3)
#   - miniscratch_probe hardware diagnostic CLI (/usr/local/bin)
#   - Numark MixTrack Go USB HID/MIDI + FAT32/exFAT USB stick auto-mount udev rules
#   - Preserves FAT32 /boot/firmware intact for Raspberry Pi Imager OS Customisation!
#
# Usage (must run as root / sudo on Linux x86_64 with qemu-user-static or Linux aarch64):
#   sudo bash packaging/raspi/build_raspi_image.sh
#   sudo bash packaging/raspi/build_raspi_image.sh --stage-dir dist/raspi-arm64-stage --output dist/MiniScratch-RaspiOS-arm64.img.xz
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
STAGE_DIR="${ROOT_DIR}/dist/raspi-arm64-stage"
OUTPUT_XZ="${ROOT_DIR}/dist/MiniScratch-RaspiOS-arm64.img.xz"
BASE_URL="${RASPIOS_BASE_URL:-https://downloads.raspberrypi.com/raspios_lite_arm64_latest}"
BASE_IMAGE=""
EXTRA_MB=512

while [[ $# -gt 0 ]]; do
    case "$1" in
        --stage-dir)  STAGE_DIR="$2"; shift 2 ;;
        --output)     OUTPUT_XZ="$2"; shift 2 ;;
        --base-image) BASE_IMAGE="$2"; shift 2 ;;
        --base-url)   BASE_URL="$2"; shift 2 ;;
        --extra-mb)   EXTRA_MB="$2"; shift 2 ;;
        *) echo "[ERROR] Unknown argument: $1" >&2; exit 1 ;;
    esac
done

if [[ "$(id -u)" -ne 0 ]]; then
    echo "[ERROR] build_raspi_image.sh must be run as root (use sudo)." >&2
    exit 1
fi

for req in curl xz losetup parted e2fsck resize2fs mount umount chroot; do
    if ! command -v "${req}" >/dev/null 2>&1; then
        echo "[ERROR] Required host tool not found: ${req}" >&2
        exit 1
    fi
done

if [[ ! -f "${STAGE_DIR}/bin/miniscratchd" || ! -d "${STAGE_DIR}/vst3/MiniScratch.vst3" ]]; then
    echo "[ERROR] Missing staged ARM64 binaries in ${STAGE_DIR}. Run scripts/build_raspi_release.sh first." >&2
    exit 1
fi

HOST_ARCH="$(uname -m)"
USE_QEMU=0
if [[ "${HOST_ARCH}" != "aarch64" ]]; then
    if [[ ! -x /usr/bin/qemu-aarch64-static ]]; then
        echo "[ERROR] Cross-building Raspberry Pi OS image on ${HOST_ARCH} requires /usr/bin/qemu-aarch64-static (install qemu-user-static)." >&2
        exit 1
    fi
    USE_QEMU=1
fi

WORK_DIR="$(mktemp -d "${TMPDIR:-/tmp}/miniscratch-raspi-img.XXXXXX")"
MNT="${WORK_DIR}/mnt"
IMG="${WORK_DIR}/MiniScratch-RaspiOS-arm64.img"
LOOP_DEV=""
RESOLV_BAK="${WORK_DIR}/resolv.conf.bak"
HAD_RESOLV_LINK=0
RESOLV_TARGET=""

cleanup() {
    set +e
    if [[ -n "${MNT}" && -d "${MNT}" ]]; then
        if [[ "${USE_QEMU}" -eq 1 && -f "${MNT}/usr/bin/qemu-aarch64-static" ]]; then
            rm -f "${MNT}/usr/bin/qemu-aarch64-static"
        fi
        if [[ "${HAD_RESOLV_LINK}" -eq 1 && -n "${RESOLV_TARGET}" ]]; then
            rm -f "${MNT}/etc/resolv.conf"
            ln -s "${RESOLV_TARGET}" "${MNT}/etc/resolv.conf"
        elif [[ -f "${RESOLV_BAK}" ]]; then
            cp -a "${RESOLV_BAK}" "${MNT}/etc/resolv.conf"
        fi
        for mp in "${MNT}/dev/pts" "${MNT}/dev" "${MNT}/proc" "${MNT}/sys" "${MNT}/boot/firmware" "${MNT}"; do
            if mountpoint -q "${mp}"; then
                umount "${mp}" || umount -lf "${mp}"
            fi
        done
    fi
    if [[ -n "${LOOP_DEV}" ]]; then
        losetup -d "${LOOP_DEV}" || true
    fi
    rm -rf "${WORK_DIR}"
}
trap cleanup EXIT

# 1. Obtain & decompress official Raspberry Pi OS Lite 64-bit base image
mkdir -p "${MNT}" "$(dirname "${OUTPUT_XZ}")"
if [[ -n "${BASE_IMAGE}" ]]; then
    echo "=== [Raspi Image] Using local base image: ${BASE_IMAGE} ==="
    if [[ "${BASE_IMAGE}" == *.xz ]]; then
        xz -dc "${BASE_IMAGE}" > "${IMG}"
    else
        cp "${BASE_IMAGE}" "${IMG}"
    fi
else
    BASE_XZ="${WORK_DIR}/raspios-lite-arm64.img.xz"
    echo "=== [Raspi Image] Downloading official Raspberry Pi OS Lite 64-bit ==="
    curl --fail --location --retry 5 --retry-delay 5 -o "${BASE_XZ}" "${BASE_URL}"
    echo "=== [Raspi Image] Decompressing base image ==="
    xz -dc "${BASE_XZ}" > "${IMG}"
    rm -f "${BASE_XZ}"
fi

# 2. Expand rootfs partition (p2) cleanly while leaving FAT32 /boot/firmware (p1) untouched
echo "=== [Raspi Image] Expanding rootfs partition by +${EXTRA_MB} MiB ==="
truncate -s "+${EXTRA_MB}M" "${IMG}"
parted -s "${IMG}" resizepart 2 100%

LOOP_DEV="$(losetup -fP --show "${IMG}")"
echo "=== [Raspi Image] Attached loop device: ${LOOP_DEV} ==="

set +e
e2fsck -f -p "${LOOP_DEV}p2"
FSCK_RC=$?
set -e
if [[ "${FSCK_RC}" -gt 1 ]]; then
    echo "[ERROR] e2fsck failed on ${LOOP_DEV}p2 with exit code ${FSCK_RC}" >&2
    exit "${FSCK_RC}"
fi
resize2fs "${LOOP_DEV}p2"

# 3. Mount rootfs & boot partitions
mount "${LOOP_DEV}p2" "${MNT}"
mkdir -p "${MNT}/boot/firmware"
mount "${LOOP_DEV}p1" "${MNT}/boot/firmware"

# 4. Install MiniScratch ARM64 binaries, VST3 plugins, udev rules, RT limits, systemd unit & docs
echo "=== [Raspi Image] Installing MiniScratch Standalone, VST3 Plugins & Headless Daemon ==="
install -m 0755 "${STAGE_DIR}/bin/MiniScratch" "${MNT}/usr/local/bin/MiniScratch"
install -m 0755 "${STAGE_DIR}/bin/MiniScratch MIDI Bridge" "${MNT}/usr/local/bin/MiniScratch MIDI Bridge"
install -m 0755 "${STAGE_DIR}/bin/miniscratchd" "${MNT}/usr/local/bin/miniscratchd"
install -m 0755 "${STAGE_DIR}/bin/miniscratch_probe" "${MNT}/usr/local/bin/miniscratch_probe"

mkdir -p "${MNT}/usr/lib/vst3" "${MNT}/usr/local/lib"
rm -rf "${MNT}/usr/lib/vst3/MiniScratch.vst3" "${MNT}/usr/lib/vst3/MiniScratch MIDI Bridge.vst3"
cp -a "${STAGE_DIR}/vst3/MiniScratch.vst3" "${MNT}/usr/lib/vst3/"
cp -a "${STAGE_DIR}/vst3/MiniScratch MIDI Bridge.vst3" "${MNT}/usr/lib/vst3/"
ln -sfn /usr/lib/vst3 "${MNT}/usr/local/lib/vst3"

mkdir -p "${MNT}/usr/share/icons/hicolor/512x512/apps" "${MNT}/usr/share/applications"
install -m 0644 "${ROOT_DIR}/assets/icons/miniscratch_icon_512.png" "${MNT}/usr/share/icons/hicolor/512x512/apps/miniscratch.png"

cat > "${MNT}/usr/share/applications/miniscratch.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=MiniScratch
Comment=Portablism & DAW-Recordable Scratch Instrument (GlitchyGloomy)
Exec=/usr/local/bin/MiniScratch
Icon=miniscratch
Terminal=false
Categories=AudioVideo;Audio;Music;
EOF

cat > "${MNT}/usr/share/applications/miniscratch-midi-bridge.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=MiniScratch MIDI Bridge
Comment=Numark MixTrack Go Canonical MIDI Bridge
Exec="/usr/local/bin/MiniScratch MIDI Bridge"
Icon=miniscratch
Terminal=false
Categories=AudioVideo;Audio;Music;
EOF

mkdir -p "${MNT}/etc/udev/rules.d" "${MNT}/etc/security/limits.d" "${MNT}/etc/systemd/system"
install -m 0644 "${ROOT_DIR}/packaging/raspi/99-mixtrack-go.rules" "${MNT}/etc/udev/rules.d/99-mixtrack-go.rules"
install -m 0644 "${ROOT_DIR}/packaging/raspi/99-miniscratch-rt.conf" "${MNT}/etc/security/limits.d/99-miniscratch-rt.conf"
install -m 0644 "${ROOT_DIR}/packaging/raspi/miniscratchd.service" "${MNT}/etc/systemd/system/miniscratchd.service"

mkdir -p "${MNT}/media/usb" "${MNT}/var/lib/miniscratch" "${MNT}/usr/local/share/doc/miniscratch"
install -m 0664 "${ROOT_DIR}/packaging/raspi/miniscratch.default.json" "${MNT}/media/usb/miniscratch.json"
install -m 0664 "${ROOT_DIR}/packaging/raspi/miniscratch.default.json" "${MNT}/var/lib/miniscratch/miniscratch.json"
install -m 0644 "${ROOT_DIR}/LICENSE" "${MNT}/usr/local/share/doc/miniscratch/LICENSE"
install -m 0644 "${ROOT_DIR}/README.md" "${MNT}/usr/local/share/doc/miniscratch/README.md"
if [[ -f "${ROOT_DIR}/docs/USER_GUIDE.md" ]]; then
    install -m 0644 "${ROOT_DIR}/docs/USER_GUIDE.md" "${MNT}/usr/local/share/doc/miniscratch/USER_GUIDE.md"
fi

cat > "${MNT}/etc/motd" <<'EOF'

======================================================================
  MiniScratch Portablism Appliance (GlitchyGloomy) — Raspberry Pi OS
======================================================================
  Headless Daemon:  sudo systemctl status miniscratchd
  Live Logs:        journalctl -u miniscratchd -f
  Web Companion UI: http://<hostname>.local:8080
  Hardware Probe:   miniscratch_probe
  Standalone GUI:   /usr/local/bin/MiniScratch
  VST3 Plugins:     /usr/lib/vst3/MiniScratch.vst3
  USB Scratch Dir:  /media/usb (auto-mounts FAT32/exFAT sticks)
======================================================================

EOF

# 5. Prepare chroot environment & install runtime dependencies + service user
if [[ "${USE_QEMU}" -eq 1 ]]; then
    cp /usr/bin/qemu-aarch64-static "${MNT}/usr/bin/qemu-aarch64-static"
fi

if [[ -L "${MNT}/etc/resolv.conf" ]]; then
    HAD_RESOLV_LINK=1
    RESOLV_TARGET="$(readlink "${MNT}/etc/resolv.conf")"
    rm -f "${MNT}/etc/resolv.conf"
elif [[ -f "${MNT}/etc/resolv.conf" ]]; then
    cp -a "${MNT}/etc/resolv.conf" "${RESOLV_BAK}"
fi
cp /etc/resolv.conf "${MNT}/etc/resolv.conf"

mount --bind /dev "${MNT}/dev"
mount --bind /dev/pts "${MNT}/dev/pts"
mount -t proc proc "${MNT}/proc"
mount -t sysfs sysfs "${MNT}/sys"

echo "=== [Raspi Image] Provisioning runtime packages, user, and systemd service in chroot ==="
chroot "${MNT}" /bin/bash -euo pipefail <<'CHROOT_EOF'
export DEBIAN_FRONTEND=noninteractive
apt-get update

# Handle Debian 12 (libasound2) and Debian 13 Trixie (libasound2t64) cleanly
if apt-cache show libasound2t64 >/dev/null 2>&1; then
    ALSA_PKG="libasound2t64"
else
    ALSA_PKG="libasound2"
fi

apt-get install -y --no-install-recommends \
    "${ALSA_PKG}" \
    libudev1 \
    libfreetype6 \
    libfontconfig1 \
    libx11-6 \
    libxext6 \
    libxrandr2 \
    libxinerama1 \
    libxcursor1 \
    libxcomposite1 \
    libxrender1 \
    libgl1 \
    exfatprogs \
    dosfstools \
    avahi-daemon

# Create dedicated system user so miniscratchd works with ANY custom username set in Raspberry Pi Imager
if ! id -u miniscratch >/dev/null 2>&1; then
    useradd --system --no-create-home --home-dir /var/lib/miniscratch \
        --shell /usr/sbin/nologin --groups audio,plugdev,input miniscratch || \
    useradd --system --no-create-home --home-dir /var/lib/miniscratch \
        --shell /usr/sbin/nologin --groups audio miniscratch
fi
chown -R miniscratch:audio /media/usb /var/lib/miniscratch
chmod 2775 /media/usb /var/lib/miniscratch

# Enable miniscratchd & avahi-daemon at boot
mkdir -p /etc/systemd/system/multi-user.target.wants
ln -sf /etc/systemd/system/miniscratchd.service /etc/systemd/system/multi-user.target.wants/miniscratchd.service
systemctl enable avahi-daemon.service || true

# Verify miniscratchd executes cleanly inside the actual target Raspberry Pi OS rootfs!
/usr/local/bin/miniscratchd --smoke-test

# Clean apt caches to keep compressed .img.xz lean
apt-get clean
rm -rf /var/lib/apt/lists/* /tmp/* /var/tmp/*
CHROOT_EOF

# 6. Restore resolv.conf, remove qemu helper, unmount cleanly, verify fs, and compress
echo "=== [Raspi Image] Unmounting image partitions ==="
if [[ "${USE_QEMU}" -eq 1 ]]; then
    rm -f "${MNT}/usr/bin/qemu-aarch64-static"
fi
if [[ "${HAD_RESOLV_LINK}" -eq 1 && -n "${RESOLV_TARGET}" ]]; then
    rm -f "${MNT}/etc/resolv.conf"
    ln -s "${RESOLV_TARGET}" "${MNT}/etc/resolv.conf"
    HAD_RESOLV_LINK=0
elif [[ -f "${RESOLV_BAK}" ]]; then
    cp -a "${RESOLV_BAK}" "${MNT}/etc/resolv.conf"
    rm -f "${RESOLV_BAK}"
fi

sync
umount "${MNT}/dev/pts"
umount "${MNT}/dev"
umount "${MNT}/proc"
umount "${MNT}/sys"
umount "${MNT}/boot/firmware"
umount "${MNT}"

set +e
e2fsck -f -p "${LOOP_DEV}p2"
FSCK_FINAL_RC=$?
set -e
if [[ "${FSCK_FINAL_RC}" -gt 1 ]]; then
    echo "[ERROR] Final e2fsck failed with exit code ${FSCK_FINAL_RC}" >&2
    exit "${FSCK_FINAL_RC}"
fi

losetup -d "${LOOP_DEV}"
LOOP_DEV=""

echo "=== [Raspi Image] Compressing to ${OUTPUT_XZ} (xz -T0 -6) ==="
xz -T0 -6 -c "${IMG}" > "${OUTPUT_XZ}"
sha256sum "${OUTPUT_XZ}" > "${OUTPUT_XZ}.sha256"

echo ""
echo "=== [Raspi Image] Complete! ==="
ls -lh "${OUTPUT_XZ}" "${OUTPUT_XZ}.sha256"
echo "Flash directly using Raspberry Pi Imager -> Choose OS -> Use custom -> $(basename "${OUTPUT_XZ}")"
