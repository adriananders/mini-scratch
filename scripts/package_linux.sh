#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build, test, and package Linux Desktop x86_64 MiniScratch release tarball.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-linux"
DIST_NAME="MiniScratch-Linux-x86_64"
STAGE_DIR="${ROOT_DIR}/dist/${DIST_NAME}"
TARBALL="${ROOT_DIR}/dist/${DIST_NAME}.tar.gz"
SKIP_BUILD=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --skip-build) SKIP_BUILD=1; shift ;;
        --build-dir)  BUILD_DIR="$2"; shift 2 ;;
        *) echo "[ERROR] Unknown argument: $1" >&2; exit 1 ;;
    esac
done

if [[ "${SKIP_BUILD}" -eq 0 ]]; then
    echo "=== [Linux x86_64] Configuring CMake Release ==="
    cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DMINISCRATCH_HEADLESS=OFF \
        -DMINISCRATCH_STEAMDECK=OFF \
        -DMINISCRATCH_BUILD_PLUGIN=ON \
        -DMINISCRATCH_BUILD_BRIDGE=ON \
        -DMINISCRATCH_BUILD_TOOLS=ON \
        -DMINISCRATCH_BUILD_TESTS=ON \
        -DMINISCRATCH_ENABLE_HID=ON

    echo "=== [Linux x86_64] Building all targets ==="
    cmake --build "${BUILD_DIR}" --parallel

    echo "=== [Linux x86_64] Running Catch2 suite & headless smoke test ==="
    if command -v xvfb-run >/dev/null 2>&1; then
        xvfb-run -a ctest --test-dir "${BUILD_DIR}" --output-on-failure
    else
        ctest --test-dir "${BUILD_DIR}" --output-on-failure
    fi
    "${BUILD_DIR}/miniscratchd_artefacts/Release/miniscratchd" --smoke-test
fi

rm -rf "${STAGE_DIR}"
mkdir -p "${STAGE_DIR}/bin" "${STAGE_DIR}/vst3" "${STAGE_DIR}/udev" "${STAGE_DIR}/share"

echo "=== [Linux x86_64] Staging binaries & VST3 bundles ==="
install -m 0755 "${BUILD_DIR}/MiniScratch_artefacts/Release/Standalone/MiniScratch" "${STAGE_DIR}/bin/MiniScratch"
install -m 0755 "${BUILD_DIR}/MiniScratchMidiBridge_artefacts/Release/Standalone/MiniScratch MIDI Bridge" "${STAGE_DIR}/bin/MiniScratch MIDI Bridge"
install -m 0755 "${BUILD_DIR}/miniscratchd_artefacts/Release/miniscratchd" "${STAGE_DIR}/bin/miniscratchd"
install -m 0755 "${BUILD_DIR}/miniscratch_probe_artefacts/Release/miniscratch_probe" "${STAGE_DIR}/bin/miniscratch_probe"

cp -a "${BUILD_DIR}/MiniScratch_artefacts/Release/VST3/MiniScratch.vst3" "${STAGE_DIR}/vst3/"
cp -a "${BUILD_DIR}/MiniScratchMidiBridge_artefacts/Release/VST3/MiniScratch MIDI Bridge.vst3" "${STAGE_DIR}/vst3/"

install -m 0644 "${ROOT_DIR}/packaging/raspi/99-mixtrack-go.rules" "${STAGE_DIR}/udev/99-mixtrack-go.rules"
install -m 0644 "${ROOT_DIR}/assets/icons/miniscratch_icon_512.png" "${STAGE_DIR}/share/miniscratch.png"
install -m 0755 "${ROOT_DIR}/packaging/linux/install_linux.sh" "${STAGE_DIR}/install_linux.sh"
cp "${ROOT_DIR}/LICENSE" "${ROOT_DIR}/README.md" "${STAGE_DIR}/"
if [[ -f "${ROOT_DIR}/docs/USER_GUIDE.md" ]]; then
    cp "${ROOT_DIR}/docs/USER_GUIDE.md" "${STAGE_DIR}/"
fi

echo "=== [Linux x86_64] Verifying miniscratchd has zero X11 dependencies ==="
if ldd "${STAGE_DIR}/bin/miniscratchd" | grep -qi "libX11"; then
    echo "[ERROR] miniscratchd unexpectedly links libX11!" >&2
    exit 1
fi

tar -czf "${TARBALL}" -C "${ROOT_DIR}/dist" "${DIST_NAME}"
echo "=== [Linux x86_64] Tarball created: ${TARBALL} ==="
