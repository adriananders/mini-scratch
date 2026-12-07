# MiniScratch

**A Cross-Platform JUCE Portablism & DAW-Recordable Scratch Instrument for the Numark Mixtrack Go**

MiniScratch transforms the ultra-portable **$99 Numark Mixtrack Go** into a dedicated, zero-compromise portablism instrument and studio-grade DAW scratch plugin—inspired by the **Portablism Gear SC500**, **NKYC Lab SHINOBI FADER M**, and **Mixxx** (`mixxxdj/mixxx`).

- **Complete User Guide (Standalone, VST3/AU, All Major DAWs, Raspberry Pi & Steam Deck):** [docs/USER_GUIDE.md](docs/USER_GUIDE.md)
- **Design Proposal:** [docs/DESIGN_PROPOSAL.md](docs/DESIGN_PROPOSAL.md)
- **Virtual Crate & Preset Format (`v2`):** [docs/PRESET_FORMAT.md](docs/PRESET_FORMAT.md)
- **Steam Deck Native Linux Guide:** [docs/STEAMDECK.md](docs/STEAMDECK.md)
- **Interactive UI & Feature Slide Deck:** [docs/presentation.html](docs/presentation.html) *(open directly in any browser)*
- **Engineering Progress Ledger:** [docs/PROGRESS_LEDGER.md](docs/PROGRESS_LEDGER.md)

---

## Supported Platforms & Automated GitHub Releases

| Platform | GitHub Release Assets | Controller Modes | Headful / Headless |
|---|---|---|---|
| **macOS** (Universal `arm64` + `x86_64`) | **Developer ID Signed, Notarized & Stapled** `.dmg` & `.zip` (`MiniScratch.app`, `MiniScratch MIDI Bridge.app`, `VST3`, `AU`, `miniscratch_probe`, `miniscratchd`) | MIDI Mode (DAW Record) + HID / Direct + BLE MIDI | Headful + `--headless` (`miniscratchd`) |
| **Windows** (`x64`) | `MiniScratch-Windows-x64-Setup.exe` & portable `.zip` (Standalone Apps · **VST3** · MIDI Bridge · Probe) | MIDI Mode (DAW Record) + HID / Direct + BLE MIDI | Headful + `--headless` (`miniscratchd`) |
| **Linux Desktop** (`x86_64`) | `MiniScratch-Linux-x86_64.tar.gz` (Standalone Apps · **VST3** · MIDI Bridge · `miniscratchd` · Probe) | Direct ALSA/MIDI + `hidraw` USB HID | Headful + Zero-X11 `miniscratchd` |
| **Raspberry Pi** (`arm64`: Zero 2 W / Pi 4 / Pi 5) | 1. **`MiniScratch-RaspiOS-arm64.img.xz`** (All-in-One **Raspberry Pi Imager** image)<br>2. **`MiniScratch-Raspi-arm64-VST3-Plugins.tar.gz`** (Individual VST3 plugins)<br>3. **`MiniScratch-Raspi-arm64-Standalone.tar.gz`** (Standalone GUI + `miniscratchd` + Probe) | Direct ALSA RawMIDI + `hidraw` USB HID | **Turnkey Headless Appliance (`:8080`) + Desktop GUI/VST3** |
| **Steam Deck** (SteamOS 3.x `x86_64`) | `MiniScratch-SteamDeck-x86_64.tar.gz` (Native Linux ELF + Steam Gaming Mode Shortcut & Grid Art) | Direct ALSA/PipeWire 4-ch Audio + USB MIDI + `hidraw` | **`1280×800` Gamescope Fullscreen Touch UI** |
| **iOS & iPadOS** *(Source-Only)* | Build & deploy locally via `./scripts/build_ios.sh` + Xcode (not distributed via App Store) | USB-C (4-ch Audio + MIDI) + **Bluetooth LE MIDI** + Multi-Touch | Adaptive Docked-Stand & Touch UI |

### Cutting a Signed GitHub Release

Pushing any `v*` tag (or running **Actions → Build, Sign & Release MiniScratch → Run workflow (`mode: publish`)**) automatically builds, tests, code-signs/notarizes macOS with the Apple Developer ID account, builds the all-in-one Raspberry Pi OS Imager image, generates `SHA256SUMS.txt`, and publishes all assets to GitHub Releases:

```bash
git tag v0.1.0
git push origin v0.1.0
```

> Non-sensitive signing metadata lives in [.env.ci](.env.ci). Private signing credentials are stored strictly in GitHub Actions Secrets (syncable locally via `./scripts/sync_github_secrets.sh /path/to/.env` without printing secret values).

---

## Quick Start

### 1. Build on macOS / Linux Desktop
```bash
chmod +x scripts/*.sh packaging/raspi/setup_pi.sh
./scripts/build_desktop.sh Release
```
This builds **MiniScratch Standalone, VST3, AU (macOS), MiniScratch MIDI Bridge, `miniscratchd`, `miniscratch_probe`**, and runs the full **Catch2 v3** determinism & DSP test suite.

### 2. Build on Windows (Visual Studio 2022 Developer PowerShell)
```powershell
.\scripts\build_windows.ps1 -Config Release
```

### 3. Phase 0: Capture & Verify Your Numark Mixtrack Go Hardware
Plug your Numark Mixtrack Go into USB-C and run:
```bash
./build/miniscratch_probe_artefacts/Release/miniscratch_probe --export-json mixtrack_go_map.json
```
- Lists all Audio, MIDI, and USB HID (`VID/PID`) interfaces.
- Sends the Numark/Serato startup state-dump SysEx (`F0 00 20 7F 03 01 F7` + `F0 00 01 3F 3C 48 F7`).
- Prints every live MIDI byte and cumulative jog ticks (spin one exact revolution to verify `intervalsPerRev`).
- Drop your tuned `mixtrack_go_map.json` into `~/Library/Application Support/MiniScratch/` (macOS), `%APPDATA%\MiniScratch\` (Windows), or `/media/usb/` (Raspberry Pi) to override any hardware mapping without recompiling!

---

## Recording Perfect Scratch Routines in Ableton Live (MIDI Mode)

MiniScratch solves Ableton Live's multi-channel MIDI flattening, undefined-CC drops, and relative jog wheel sticker drift via the **Channel-1 Canonical Scratch-MIDI Protocol** (14-bit Pitch Bend anchored platter phase + `CC 64/66` Touch Gates + 14-bit `CC 1/33` Crossfader + Piano-Roll-editable Notes `C1–G5`):

1. **Single-Track Ableton Setup (Recommended):**
   - Put **MiniScratch MIDI Bridge** on Track 1 (`MIDI From: Numark Mixtrack Go — All Channels`) to pack multi-channel controller data into collision-free Channel-1 Canonical Scratch-MIDI.
   - Put **MiniScratch** (AU or VST3) on Track 2 with `MIDI From: Track 1 (MiniScratch MIDI Bridge)` and select **`MODE: MIDI (DAW REC)`** in MiniScratch's top bar.
   - Arm Track 2 and hit **Record** — your entire scratch routine (platter cuts, crossfader crabs, hot cues, Transformer gates, Pitch Synth notes, Acapella/Instrumental drops) records into a single editable Ableton MIDI clip with **sample-accurate, buffer-size-independent playback and Freeze/Flatten**!
2. **Native MPE Mode (Zero Bridge):**
   - Drop **MiniScratch** directly onto a MIDI Track in Ableton Live 11/12, right-click its title bar → **Enable MPE Mode**, and set `MIDI From: Numark Mixtrack Go`.
3. **Non-Recordable Live VST/AU Jamming (`HID / DIRECT` Mode):**
   - Click the top-bar mode switch to **`MODE: HID / DIRECT`** — MiniScratch grabs your Mixtrack Go directly via OS RawMIDI/`hidapi` bypassing Ableton's MIDI routing completely.

---

## Build & Deploy to iPhone / iPad Locally via Xcode (No App Store Required)

You can compile and install both the **MiniScratch Universal App** and **AUv3 Extension** directly onto your own iPhone or iPad using Xcode (even with a **free Apple ID**):

```bash
# Optional: pass your 10-char Apple Team ID, or pick it interactively inside Xcode
# export MINISCRATCH_IOS_TEAM_ID=YOURTEAMID
./scripts/build_ios.sh
open build-ios/MiniScratch.xcodeproj
```

1. In Xcode, select the **`MiniScratch_Standalone`** target → **Signing & Capabilities** → choose your **Personal Team** (free Apple ID) or Developer Team (repeat for `MiniScratch_AUv3` if using AUv3 in AUM/Logic for iPad).
2. Connect your iPhone or iPad via USB-C/Lightning, select it as the Run destination, and press **⌘R**.
3. On first launch (free Apple ID), go to **Settings → General → VPN & Device Management** on your iOS device and trust your signing profile.
4. **Connect your Mixtrack Go:**
   - **Wired USB-C:** Plug directly into iPad / iPhone 15+ for simultaneous 24-bit/48 kHz 4-ch audio (Main + Headphones) and USB-MIDI.
   - **Wireless Bluetooth LE MIDI (Power Bank):** Power the Mixtrack Go from a 5V USB power bank, tap **`BLE MIDI`** inside MiniScratch, and pair directly in-app (`CABTMIDICentralViewController`).

---

## Steam Deck Native Linux Binary (SteamOS Gaming Mode)

Launch **MiniScratch** natively right from the **Steam Deck primary OS UI (Gaming Mode)** at borderless `1280×800` touchscreen fullscreen — zero root / `steamos-readonly` changes required:

```bash
# Build portable SteamOS-compatible Linux x86_64 tarball (from macOS/Linux/Windows via Docker,
# or omit --docker on Linux x86_64 / Steam Deck Distrobox):
./scripts/build_steamdeck.sh --docker

# On the Steam Deck, extract & run the zero-root installer:
tar -xzf MiniScratch-SteamDeck-x86_64.tar.gz && cd MiniScratch-SteamDeck-x86_64
./install_steamdeck.sh
```

See [docs/STEAMDECK.md](docs/STEAMDECK.md) for full Gaming Mode artwork registration, 4-channel MixTrack Go USB-C audio routing, and Virtual Crate syncing.

---

## Raspberry Pi Headless Portablism Appliance (`miniscratchd`)

Turn a **Raspberry Pi Zero 2 W / Pi 4 / Pi 5** + **Mixtrack Go** + **USB power bank** into a boot-and-cut SC500-class rig:

```bash
git clone https://github.com/adriananders/mini-scratch.git
cd mini-scratch
./packaging/raspi/setup_pi.sh
```

Prepare any FAT32/exFAT USB stick with:
```text
/media/usb/
├── samples/          # Deck 1 skipless scratch sentences (.wav, .mp3, .flac)
├── beats/            # Deck 2 looper beats
├── stems/            # 4-WAV stem packs (*.stems/{vocals,drums,bass,other}.wav)
├── recordings/       # Auto-saved 24-bit/48kHz WAV takes (Shift + Cue 2)
└── miniscratch.json  # Optional SC500-style fader/platter config
```
Open **`http://miniscratch.local:8080`** from any phone on the same Wi-Fi/hotspot to calibrate cut-in lag, flip hamster/dual-cut, or trigger WAV recording.

---

## License

Licensed under **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** — see [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).
