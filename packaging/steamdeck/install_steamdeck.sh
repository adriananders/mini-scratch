#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Zero-root Steam Deck installer for MiniScratch (survives SteamOS read-only root updates!).
# Installs into ~/.local/share/MiniScratch and registers MiniScratch directly into
# SteamOS Gaming Mode (primary OS UI) with custom artwork.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
INSTALL_DIR="${MINISCRATCH_INSTALL_DIR:-$HOME/.local/share/MiniScratch}"
APPS_DIR="$HOME/.local/share/applications"
ICON_DIR="$HOME/.local/share/icons/hicolor/scalable/apps"

echo "================================================================="
echo " MiniScratch — Steam Deck Native Linux Installer (Zero-Root)"
echo "================================================================="

# Locate compiled MiniScratch ELF binary (from release tarball OR local build-steamdeck/)
SRC_BIN=""
for candidate in \
    "$SCRIPT_DIR/MiniScratch" \
    "$SCRIPT_DIR/../../build-steamdeck/MiniScratch_artefacts/Release/Standalone/MiniScratch" \
    "$SCRIPT_DIR/../../build-steamdeck/MiniScratch_artefacts/Standalone/MiniScratch"; do
    if [[ -f "$candidate" ]]; then
        SRC_BIN="$candidate"
        break
    fi
done

if [[ -z "$SRC_BIN" ]]; then
    echo "[ERROR] MiniScratch Linux binary not found!" >&2
    echo "Build it first with ./scripts/build_steamdeck.sh or run this inside an unpacked release tarball." >&2
    exit 1
fi

mkdir -p "$INSTALL_DIR/Recordings" "$APPS_DIR" "$ICON_DIR"

echo "[1/4] Installing native binary & launcher to $INSTALL_DIR..."
install -m 0755 "$SRC_BIN" "$INSTALL_DIR/MiniScratch"
install -m 0755 "$SCRIPT_DIR/launch_steamdeck.sh" "$INSTALL_DIR/launch_steamdeck.sh"
install -m 0755 "$SCRIPT_DIR/register_steam_shortcut.py" "$INSTALL_DIR/register_steam_shortcut.py"

for opt_tool in miniscratch_probe miniscratchd; do
    if [[ -f "$SCRIPT_DIR/$opt_tool" ]]; then
        install -m 0755 "$SCRIPT_DIR/$opt_tool" "$INSTALL_DIR/$opt_tool"
    fi
done

echo "[2/4] Installing app icons & Desktop Mode launcher..."
install -m 0644 "$SCRIPT_DIR/miniscratch.svg" "$ICON_DIR/miniscratch.svg"
install -m 0644 "$SCRIPT_DIR/miniscratch.svg" "$INSTALL_DIR/miniscratch.svg"

for pair in \
    "miniscratch_icon.png:512x512" \
    "miniscratch_icon_512.png:512x512" \
    "miniscratch_icon_256.png:256x256" \
    "miniscratch_icon_128.png:128x128"; do
    fname="${pair%%:*}"
    sz="${pair##*:}"
    src_icon=""
    if [[ -f "$SCRIPT_DIR/$fname" ]]; then
        src_icon="$SCRIPT_DIR/$fname"
    elif [[ -f "$SCRIPT_DIR/../../assets/icons/$fname" ]]; then
        src_icon="$SCRIPT_DIR/../../assets/icons/$fname"
    fi
    if [[ -n "$src_icon" ]]; then
        mkdir -p "$HOME/.local/share/icons/hicolor/$sz/apps"
        install -m 0644 "$src_icon" "$HOME/.local/share/icons/hicolor/$sz/apps/miniscratch.png"
        if [[ "$sz" == "512x512" ]]; then
            install -m 0644 "$src_icon" "$INSTALL_DIR/miniscratch_icon.png"
        fi
    fi
done

sed "s|__INSTALL_DIR__|$INSTALL_DIR|g" "$SCRIPT_DIR/miniscratch.desktop" > "$APPS_DIR/miniscratch.desktop"
chmod 0644 "$APPS_DIR/miniscratch.desktop"

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$APPS_DIR" >/dev/null 2>&1 || true
fi

echo "[3/4] Registering MiniScratch in SteamOS Gaming Mode primary UI..."
if command -v python3 >/dev/null 2>&1; then
    python3 "$INSTALL_DIR/register_steam_shortcut.py" --install-dir "$INSTALL_DIR"
else
    echo "[WARN] python3 not found; you can add MiniScratch to Steam manually via right-click -> Add to Steam."
fi

echo "[4/4] Done!"
echo ""
echo "Next steps on your Steam Deck:"
echo "  1. Return to SteamOS Gaming Mode (or restart Steam so shortcuts.vdf reloads)."
echo "  2. Open Library -> Non-Steam -> MiniScratch and launch!"
echo "  3. Plug your Numark MixTrack Go into the Steam Deck USB-C port (or hub)."
echo "  4. Tap AUDIO in the top bar to pick 'Numark MixTrack Go Audio' (Ch 1-2 Main, Ch 3-4 Cue)."
echo "  5. Copy any .mscratch.json Virtual Crate into $INSTALL_DIR/"
