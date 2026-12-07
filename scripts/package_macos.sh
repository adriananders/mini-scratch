#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build, code-sign, notarize, staple, and package macOS Universal (arm64 + x86_64) MiniScratch release.
#
# Usage:
#   ./scripts/package_macos.sh                         # Build Universal + ad-hoc sign (or Developer ID if env set)
#   ./scripts/package_macos.sh --skip-build            # Package existing build/ directory
#   ./scripts/package_macos.sh --sign --notarize       # Require Developer ID signing + Apple Notarization
#   ./scripts/package_macos.sh --build-dir build-rel --skip-build --sign
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
SKIP_BUILD=0
DO_SIGN="auto"
DO_NOTARIZE="auto"
ARCHS="${CMAKE_OSX_ARCHITECTURES:-arm64;x86_64}"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --skip-build) SKIP_BUILD=1; shift ;;
        --build-dir)  BUILD_DIR="$2"; shift 2 ;;
        --sign)       DO_SIGN="yes"; shift ;;
        --no-sign)    DO_SIGN="no"; shift ;;
        --notarize)   DO_NOTARIZE="yes"; shift ;;
        --no-notarize) DO_NOTARIZE="no"; shift ;;
        --archs)      ARCHS="$2"; shift 2 ;;
        *) echo "[ERROR] Unknown argument: $1" >&2; exit 1 ;;
    esac
done

# Load non-sensitive defaults from .env.ci, then optional local .env overrides (without overwriting CI env)
if [[ -f "${ROOT_DIR}/.env.ci" ]]; then
    while IFS='=' read -r k v; do
        [[ -z "${k}" || "${k}" =~ ^[[:space:]]*# ]] && continue
        v="${v%\"}"
        v="${v#\"}"
        if [[ -z "${!k:-}" ]]; then
            export "${k}=${v}"
        fi
    done < "${ROOT_DIR}/.env.ci"
fi

if [[ -f "${ROOT_DIR}/.env" && -z "${GITHUB_ACTIONS:-}" ]]; then
    set -a
    # shellcheck source=/dev/null
    source "${ROOT_DIR}/.env"
    set +a
fi

SIGN_IDENTITY="${APPLE_DEVELOPER_ID:-}"
TEAM_ID="${APPLE_TEAM_ID:-${TEAM_ID:-}}"
APPLE_NOTARY_ID="${APPLE_ID:-}"
APPLE_NOTARY_PW="${APPLE_APP_SPECIFIC_PASSWORD:-${APP_SPECIFIC_PASSWORD:-}}"

if [[ "${SKIP_BUILD}" -eq 0 ]]; then
    echo "=== [macOS] Configuring Universal CMake (${ARCHS}) ==="
    cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_OSX_ARCHITECTURES="${ARCHS}" \
        -DMINISCRATCH_BUILD_PLUGIN=ON \
        -DMINISCRATCH_BUILD_BRIDGE=ON \
        -DMINISCRATCH_BUILD_TOOLS=ON \
        -DMINISCRATCH_BUILD_TESTS=ON \
        -DMINISCRATCH_ENABLE_HID=ON

    echo "=== [macOS] Building all targets ==="
    cmake --build "${BUILD_DIR}" --parallel

    echo "=== [macOS] Running Catch2 test suite ==="
    ctest --test-dir "${BUILD_DIR}" --output-on-failure
fi

# Locate compiled artefacts (supports both Ninja single-config and Xcode multi-config layouts)
find_artefact() {
    local rel_release="$1"
    local rel_plain="$2"
    if [[ -e "${BUILD_DIR}/${rel_release}" ]]; then
        echo "${BUILD_DIR}/${rel_release}"
    elif [[ -e "${BUILD_DIR}/${rel_plain}" ]]; then
        echo "${BUILD_DIR}/${rel_plain}"
    else
        echo "[ERROR] Missing build artefact: ${BUILD_DIR}/${rel_release}" >&2
        exit 1
    fi
}

APP_MAIN="$(find_artefact "MiniScratch_artefacts/Release/Standalone/MiniScratch.app" "MiniScratch_artefacts/Standalone/MiniScratch.app")"
VST3_MAIN="$(find_artefact "MiniScratch_artefacts/Release/VST3/MiniScratch.vst3" "MiniScratch_artefacts/VST3/MiniScratch.vst3")"
AU_MAIN="$(find_artefact "MiniScratch_artefacts/Release/AU/MiniScratch.component" "MiniScratch_artefacts/AU/MiniScratch.component")"
APP_BRIDGE="$(find_artefact "MiniScratchMidiBridge_artefacts/Release/Standalone/MiniScratch MIDI Bridge.app" "MiniScratchMidiBridge_artefacts/Standalone/MiniScratch MIDI Bridge.app")"
VST3_BRIDGE="$(find_artefact "MiniScratchMidiBridge_artefacts/Release/VST3/MiniScratch MIDI Bridge.vst3" "MiniScratchMidiBridge_artefacts/VST3/MiniScratch MIDI Bridge.vst3")"
AU_BRIDGE="$(find_artefact "MiniScratchMidiBridge_artefacts/Release/AU/MiniScratch MIDI Bridge.component" "MiniScratchMidiBridge_artefacts/AU/MiniScratch MIDI Bridge.component")"
CLI_PROBE="$(find_artefact "miniscratch_probe_artefacts/Release/miniscratch_probe" "miniscratch_probe_artefacts/miniscratch_probe")"
CLI_DAEMON="$(find_artefact "miniscratchd_artefacts/Release/miniscratchd" "miniscratchd_artefacts/miniscratchd")"

DIST_DIR="${ROOT_DIR}/dist"
STAGE_DIR="${DIST_DIR}/MiniScratch-macOS-Universal"
NOTARIZE_DIR="${ROOT_DIR}/notarize"
ENTITLEMENTS="${ROOT_DIR}/packaging/macos/entitlements.plist"

rm -rf "${STAGE_DIR}" "${NOTARIZE_DIR}"
mkdir -p "${STAGE_DIR}/CLI" "${DIST_DIR}"

echo "=== [macOS] Staging bundles & tools into ${STAGE_DIR} ==="
ditto "${APP_MAIN}" "${STAGE_DIR}/MiniScratch.app"
ditto "${APP_BRIDGE}" "${STAGE_DIR}/MiniScratch MIDI Bridge.app"
ditto "${VST3_MAIN}" "${STAGE_DIR}/MiniScratch.vst3"
ditto "${VST3_BRIDGE}" "${STAGE_DIR}/MiniScratch MIDI Bridge.vst3"
ditto "${AU_MAIN}" "${STAGE_DIR}/MiniScratch.component"
ditto "${AU_BRIDGE}" "${STAGE_DIR}/MiniScratch MIDI Bridge.component"
install -m 0755 "${CLI_PROBE}" "${STAGE_DIR}/CLI/miniscratch_probe"
install -m 0755 "${CLI_DAEMON}" "${STAGE_DIR}/CLI/miniscratchd"
install -m 0755 "${ROOT_DIR}/packaging/macos/Install_Plugins.command" "${STAGE_DIR}/Install_Plugins.command"
cp "${ROOT_DIR}/LICENSE" "${ROOT_DIR}/README.md" "${STAGE_DIR}/"
if [[ -f "${ROOT_DIR}/docs/USER_GUIDE.md" ]]; then
    cp "${ROOT_DIR}/docs/USER_GUIDE.md" "${STAGE_DIR}/"
fi

# Determine signing mode
USE_DEV_ID=0
if [[ "${DO_SIGN}" == "yes" ]]; then
    if [[ -z "${SIGN_IDENTITY}" ]]; then
        echo "[ERROR] --sign requested, but APPLE_DEVELOPER_ID is empty." >&2
        exit 1
    fi
    USE_DEV_ID=1
elif [[ "${DO_SIGN}" == "auto" && -n "${SIGN_IDENTITY}" ]]; then
    if security find-identity -v -p codesigning 2>/dev/null | grep -Fq "${SIGN_IDENTITY}"; then
        USE_DEV_ID=1
    fi
fi

APP_BUNDLES=(
    "${STAGE_DIR}/MiniScratch.app"
    "${STAGE_DIR}/MiniScratch MIDI Bridge.app"
)
PLUGIN_BUNDLES=(
    "${STAGE_DIR}/MiniScratch.vst3"
    "${STAGE_DIR}/MiniScratch MIDI Bridge.vst3"
    "${STAGE_DIR}/MiniScratch.component"
    "${STAGE_DIR}/MiniScratch MIDI Bridge.component"
)
CLI_BINS=(
    "${STAGE_DIR}/CLI/miniscratch_probe"
    "${STAGE_DIR}/CLI/miniscratchd"
)

if [[ "${USE_DEV_ID}" -eq 1 ]]; then
    echo "=== [macOS] Code signing with Developer ID (Hardened Runtime): ${SIGN_IDENTITY} ==="
    for app in "${APP_BUNDLES[@]}"; do
        codesign --force --deep --options runtime --timestamp \
            --entitlements "${ENTITLEMENTS}" \
            --sign "${SIGN_IDENTITY}" "${app}"
        codesign --verify --deep --strict --verbose=2 "${app}"
    done
    for plugin in "${PLUGIN_BUNDLES[@]}"; do
        codesign --force --deep --options runtime --timestamp \
            --sign "${SIGN_IDENTITY}" "${plugin}"
        codesign --verify --deep --strict --verbose=2 "${plugin}"
    done
    for bin in "${CLI_BINS[@]}"; do
        codesign --force --options runtime --timestamp \
            --sign "${SIGN_IDENTITY}" "${bin}"
        codesign --verify --strict --verbose=2 "${bin}"
    done
else
    echo "=== [macOS] Ad-hoc signing bundles (no Developer ID active) ==="
    for item in "${APP_BUNDLES[@]}" "${PLUGIN_BUNDLES[@]}" "${CLI_BINS[@]}"; do
        codesign --force --deep --sign - "${item}"
    done
fi

# Determine notarization mode
USE_NOTARY=0
if [[ "${DO_NOTARIZE}" == "yes" ]]; then
    if [[ "${USE_DEV_ID}" -ne 1 || -z "${APPLE_NOTARY_ID}" || -z "${APPLE_NOTARY_PW}" || -z "${TEAM_ID}" ]]; then
        echo "[ERROR] --notarize requires Developer ID signing + APPLE_ID + APPLE_APP_SPECIFIC_PASSWORD + APPLE_TEAM_ID." >&2
        exit 1
    fi
    USE_NOTARY=1
elif [[ "${DO_NOTARIZE}" == "auto" && "${USE_DEV_ID}" -eq 1 && -n "${APPLE_NOTARY_ID}" && -n "${APPLE_NOTARY_PW}" && -n "${TEAM_ID}" ]]; then
    USE_NOTARY=1
fi

if [[ "${USE_NOTARY}" -eq 1 ]]; then
    echo "=== [macOS] Submitting signed bundles to Apple Notary Service ==="
    mkdir -p "${NOTARIZE_DIR}"
    NOTARY_PAYLOAD="${NOTARIZE_DIR}/MiniScratch-Notary-Payload.zip"
    ditto -c -k --keepParent "${STAGE_DIR}" "${NOTARY_PAYLOAD}"

    xcrun notarytool submit "${NOTARY_PAYLOAD}" \
        --apple-id "${APPLE_NOTARY_ID}" \
        --password "${APPLE_NOTARY_PW}" \
        --team-id "${TEAM_ID}" \
        --wait --timeout 30m

    echo "=== [macOS] Stapling & validating Apple notarization tickets ==="
    for bundle in "${APP_BUNDLES[@]}" "${PLUGIN_BUNDLES[@]}"; do
        xcrun stapler staple "${bundle}"
        xcrun stapler validate "${bundle}"
    done
    rm -rf "${NOTARIZE_DIR}"
fi

# Package final ZIP (contains individually stapled .app, .vst3, .component bundles)
ZIP_OUT="${DIST_DIR}/MiniScratch-macOS-Universal.zip"
rm -f "${ZIP_OUT}"
echo "=== [macOS] Creating ${ZIP_OUT} ==="
ditto -c -k --keepParent "${STAGE_DIR}" "${ZIP_OUT}"

# Package final DMG (signed + notarized + stapled when Developer ID / Notary active)
DMG_OUT="${DIST_DIR}/MiniScratch-macOS-Universal.dmg"
rm -f "${DMG_OUT}"
echo "=== [macOS] Creating ${DMG_OUT} ==="
hdiutil create -volname "MiniScratch" -srcfolder "${STAGE_DIR}" -ov -format UDZO "${DMG_OUT}"

if [[ "${USE_DEV_ID}" -eq 1 ]]; then
    codesign --force --timestamp --sign "${SIGN_IDENTITY}" "${DMG_OUT}"
    codesign --verify --verbose=2 "${DMG_OUT}"
fi

if [[ "${USE_NOTARY}" -eq 1 ]]; then
    echo "=== [macOS] Notarizing & stapling DMG ==="
    xcrun notarytool submit "${DMG_OUT}" \
        --apple-id "${APPLE_NOTARY_ID}" \
        --password "${APPLE_NOTARY_PW}" \
        --team-id "${TEAM_ID}" \
        --wait --timeout 30m
    xcrun stapler staple "${DMG_OUT}"
    xcrun stapler validate "${DMG_OUT}"
    spctl -a -vvv -t open --context context:primary-signature "${DMG_OUT}" || true
fi

echo ""
echo "=== [macOS] Release Packaging Complete ==="
echo "  ZIP: ${ZIP_OUT}"
echo "  DMG: ${DMG_OUT}"
