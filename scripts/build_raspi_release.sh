#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build & package Raspberry Pi 64-bit (arm64 / aarch64) release artefacts:
#   1. dist/MiniScratch-Raspi-arm64-VST3-Plugins.tar.gz   (Individual VST3 plugins)
#   2. dist/MiniScratch-Raspi-arm64-Standalone.tar.gz     (Standalone GUI + MIDI Bridge + miniscratchd + probe)
#   3. dist/raspi-arm64-stage/                            (Staging dir consumed by packaging/raspi/build_raspi_image.sh)
#
# Usage:
#   ./scripts/build_raspi_release.sh --docker  # Build from macOS/Linux x86_64 via Debian Bookworm arm64 cross container
#   ./scripts/build_raspi_release.sh --cross   # Cross-compile directly inside a Debian multiarch arm64 environment
#   ./scripts/build_raspi_release.sh           # Native build on Raspberry Pi 64-bit (aarch64)
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-raspi-arm64"
MODE="native"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --docker)    MODE="docker"; shift ;;
        --cross)     MODE="cross"; shift ;;
        --native)    MODE="native"; shift ;;
        --build-dir) BUILD_DIR="$2"; shift 2 ;;
        *) echo "[ERROR] Unknown argument: $1" >&2; exit 1 ;;
    esac
done

if [[ "${MODE}" == "docker" ]]; then
    if ! command -v docker >/dev/null 2>&1; then
        echo "[ERROR] docker is not installed or not in PATH." >&2
        exit 1
    fi
    IMAGE_TAG="miniscratch-raspi-arm64-builder:bookworm"
    echo "=== [Raspi arm64] Building Debian Bookworm cross-compile image (${IMAGE_TAG}) ==="
    docker build --platform linux/amd64 \
        -f "${ROOT_DIR}/packaging/raspi/Dockerfile.raspi-arm64" \
        -t "${IMAGE_TAG}" \
        "${ROOT_DIR}"

    echo "=== [Raspi arm64] Compiling arm64 VST3 Plugins, Standalone Apps & Headless Daemon ==="
    docker run --rm --platform linux/amd64 \
        -v "${ROOT_DIR}:/workspace" \
        -w /workspace \
        "${IMAGE_TAG}" \
        bash ./scripts/build_raspi_release.sh --cross
    exit 0
fi

CMAKE_ARGS=(
    -S "${ROOT_DIR}"
    -B "${BUILD_DIR}"
    -G Ninja
    -DCMAKE_BUILD_TYPE=Release
    -DMINISCRATCH_HEADLESS=OFF
    -DMINISCRATCH_STEAMDECK=OFF
    -DMINISCRATCH_BUILD_PLUGIN=ON
    -DMINISCRATCH_BUILD_BRIDGE=ON
    -DMINISCRATCH_BUILD_TOOLS=ON
    -DMINISCRATCH_BUILD_TESTS=OFF
    -DMINISCRATCH_ENABLE_HID=ON
)

if [[ "${MODE}" == "cross" ]]; then
    CMAKE_ARGS+=(-DCMAKE_TOOLCHAIN_FILE="${ROOT_DIR}/cmake/ToolchainRaspiArm64.cmake")
fi

echo "=== [Raspi arm64] Configuring CMake (${MODE}) ==="
cmake "${CMAKE_ARGS[@]}"

echo "=== [Raspi arm64] Building Standalone, VST3, MIDI Bridge, miniscratchd & probe ==="
cmake --build "${BUILD_DIR}" --parallel

BIN_STANDALONE="${BUILD_DIR}/MiniScratch_artefacts/Release/Standalone/MiniScratch"
VST3_MAIN="${BUILD_DIR}/MiniScratch_artefacts/Release/VST3/MiniScratch.vst3"
BIN_BRIDGE="${BUILD_DIR}/MiniScratchMidiBridge_artefacts/Release/Standalone/MiniScratch MIDI Bridge"
VST3_BRIDGE="${BUILD_DIR}/MiniScratchMidiBridge_artefacts/Release/VST3/MiniScratch MIDI Bridge.vst3"
BIN_DAEMON="${BUILD_DIR}/miniscratchd_artefacts/Release/miniscratchd"
BIN_PROBE="${BUILD_DIR}/miniscratch_probe_artefacts/Release/miniscratch_probe"

for req in "${BIN_STANDALONE}" "${VST3_MAIN}" "${BIN_BRIDGE}" "${VST3_BRIDGE}" "${BIN_DAEMON}" "${BIN_PROBE}"; do
    if [[ ! -e "${req}" ]]; then
        echo "[ERROR] Expected Raspberry Pi arm64 artefact missing: ${req}" >&2
        exit 1
    fi
done

echo "=== [Raspi arm64] Auditing ELF architecture (must be ARM aarch64) ==="
for bin in "${BIN_STANDALONE}" "${BIN_BRIDGE}" "${BIN_DAEMON}" "${BIN_PROBE}"; do
    INFO="$(file "${bin}")"
    echo "  ${INFO}"
    if ! grep -qi "aarch64" <<< "${INFO}"; then
        echo "[ERROR] Expected ARM aarch64 binary, got: ${INFO}" >&2
        exit 1
    fi
done

echo "=== [Raspi arm64] Verifying miniscratchd has zero X11 dependencies ==="
READELF_BIN="$(command -v aarch64-linux-gnu-readelf || command -v readelf)"
if "${READELF_BIN}" -d "${BIN_DAEMON}" | grep -qi "libX11"; then
    echo "[ERROR] miniscratchd unexpectedly links libX11!" >&2
    exit 1
fi

echo "=== [Raspi arm64] Running miniscratchd --smoke-test ==="
if [[ "$(uname -m)" == "aarch64" ]]; then
    "${BIN_DAEMON}" --smoke-test
elif command -v qemu-aarch64-static >/dev/null 2>&1; then
    qemu-aarch64-static "${BIN_DAEMON}" --smoke-test
else
    echo "[WARN] qemu-aarch64-static not available; skipping host-side arm64 smoke execution."
fi

# ------------------------------------------------------------------------------
# Package 1: Individual ARM64 VST3 Plugins
# ------------------------------------------------------------------------------
DIST_DIR="${ROOT_DIR}/dist"
VST3_NAME="MiniScratch-Raspi-arm64-VST3-Plugins"
VST3_STAGE="${DIST_DIR}/${VST3_NAME}"
VST3_TAR="${DIST_DIR}/${VST3_NAME}.tar.gz"

rm -rf "${VST3_STAGE}"
mkdir -p "${VST3_STAGE}"
cp -a "${VST3_MAIN}" "${VST3_STAGE}/"
cp -a "${VST3_BRIDGE}" "${VST3_STAGE}/"
install -m 0755 "${ROOT_DIR}/packaging/raspi/install_vst3.sh" "${VST3_STAGE}/install_vst3.sh"
cp "${ROOT_DIR}/LICENSE" "${ROOT_DIR}/README.md" "${VST3_STAGE}/"
if [[ -f "${ROOT_DIR}/docs/USER_GUIDE.md" ]]; then
    cp "${ROOT_DIR}/docs/USER_GUIDE.md" "${VST3_STAGE}/"
fi
tar -czf "${VST3_TAR}" -C "${DIST_DIR}" "${VST3_NAME}"

# ------------------------------------------------------------------------------
# Package 2: Standalone GUI + MIDI Bridge + Headless Appliance Daemon & Probe
# ------------------------------------------------------------------------------
SA_NAME="MiniScratch-Raspi-arm64-Standalone"
SA_STAGE="${DIST_DIR}/${SA_NAME}"
SA_TAR="${DIST_DIR}/${SA_NAME}.tar.gz"

rm -rf "${SA_STAGE}"
mkdir -p "${SA_STAGE}/bin" "${SA_STAGE}/share" "${SA_STAGE}/system"
install -m 0755 "${BIN_STANDALONE}" "${SA_STAGE}/bin/MiniScratch"
install -m 0755 "${BIN_BRIDGE}" "${SA_STAGE}/bin/MiniScratch MIDI Bridge"
install -m 0755 "${BIN_DAEMON}" "${SA_STAGE}/bin/miniscratchd"
install -m 0755 "${BIN_PROBE}" "${SA_STAGE}/bin/miniscratch_probe"
install -m 0644 "${ROOT_DIR}/assets/icons/miniscratch_icon_512.png" "${SA_STAGE}/share/miniscratch.png"
install -m 0644 "${ROOT_DIR}/packaging/raspi/99-mixtrack-go.rules" "${SA_STAGE}/system/99-mixtrack-go.rules"
install -m 0644 "${ROOT_DIR}/packaging/raspi/99-miniscratch-rt.conf" "${SA_STAGE}/system/99-miniscratch-rt.conf"
install -m 0644 "${ROOT_DIR}/packaging/raspi/miniscratchd.service" "${SA_STAGE}/system/miniscratchd.service"
install -m 0644 "${ROOT_DIR}/packaging/raspi/miniscratch.default.json" "${SA_STAGE}/system/miniscratch.default.json"
install -m 0755 "${ROOT_DIR}/packaging/raspi/install_raspi.sh" "${SA_STAGE}/install_raspi.sh"
cp "${ROOT_DIR}/LICENSE" "${ROOT_DIR}/README.md" "${SA_STAGE}/"
if [[ -f "${ROOT_DIR}/docs/USER_GUIDE.md" ]]; then
    cp "${ROOT_DIR}/docs/USER_GUIDE.md" "${SA_STAGE}/"
fi
tar -czf "${SA_TAR}" -C "${DIST_DIR}" "${SA_NAME}"

# ------------------------------------------------------------------------------
# Combined Staging Tree for All-in-One Raspberry Pi OS Image Builder
# ------------------------------------------------------------------------------
IMG_STAGE="${DIST_DIR}/raspi-arm64-stage"
rm -rf "${IMG_STAGE}"
mkdir -p "${IMG_STAGE}/bin" "${IMG_STAGE}/vst3"
cp -a "${SA_STAGE}/bin/." "${IMG_STAGE}/bin/"
cp -a "${VST3_MAIN}" "${IMG_STAGE}/vst3/"
cp -a "${VST3_BRIDGE}" "${IMG_STAGE}/vst3/"

echo ""
echo "=== [Raspi arm64] Packaging Complete ==="
echo "  VST3 Plugins: ${VST3_TAR}"
echo "  Standalone:   ${SA_TAR}"
echo "  Image Stage:  ${IMG_STAGE}"
