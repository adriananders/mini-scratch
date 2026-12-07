#!/usr/bin/env bash
# Generate iOS / iPadOS Universal Xcode Project (Standalone App + AUv3) for local device deployment.
# Works with a free Apple ID Personal Team or a paid Apple Developer Team — no App Store required!
set -euo pipefail

BUILD_DIR="${1:-build-ios}"
TEAM_ID="${MINISCRATCH_IOS_TEAM_ID:-}"

CMAKE_ARGS=(
  -B "${BUILD_DIR}"
  -G Xcode
  -DCMAKE_SYSTEM_NAME=iOS
  -DCMAKE_OSX_DEPLOYMENT_TARGET=15.5
  -DCMAKE_OSX_ARCHITECTURES=arm64
  -DMINISCRATCH_BUILD_PLUGIN=ON
)

if [[ -n "${TEAM_ID}" ]]; then
  CMAKE_ARGS+=(-DMINISCRATCH_IOS_TEAM_ID="${TEAM_ID}")
fi

cmake "${CMAKE_ARGS[@]}"

echo ""
echo "======================================================================="
echo " Xcode iOS/iPadOS project generated at: ${BUILD_DIR}/MiniScratch.xcodeproj"
echo "======================================================================="
echo "Next steps to install on your iPhone or iPad:"
echo "  1. open ${BUILD_DIR}/MiniScratch.xcodeproj"
echo "  2. Select 'MiniScratch_Standalone' (and 'MiniScratch_AUv3') -> Signing & Capabilities"
echo "  3. Choose your Apple ID Personal Team (free) or Apple Developer Team"
echo "  4. Connect your iPhone/iPad via USB-C/Lightning and press Cmd+R (Run)!"
echo "  5. On iOS first launch: Settings -> General -> VPN & Device Management -> Trust"
echo ""
