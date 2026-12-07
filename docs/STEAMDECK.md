# MiniScratch on Steam Deck (Native SteamOS Linux Binary)

MiniScratch runs **natively as a Linux x86_64 ELF binary** directly inside **SteamOS Gaming Mode (primary OS UI)** at full **`1280×800`** touchscreen fullscreen with low-latency PipeWire/ALSA audio, USB-C Numark MixTrack Go support, and **zero root / `steamos-readonly` changes required**.

---

## 1. Build (or Download) the Steam Deck Bundle

You have three easy ways to produce `dist/MiniScratch-SteamDeck-x86_64.tar.gz`:

### Option A — Build from macOS / Windows / Linux with Docker (Recommended)
Uses an `ubuntu:22.04` (glibc 2.35) container so the ELF binary runs cleanly on every SteamOS 3.5 / 3.6 / 3.7+ Deck:
```bash
./scripts/build_steamdeck.sh --docker
```

### Option B — Build Directly on the Steam Deck inside Distrobox (No `sudo` / Read-Only Safe)
SteamOS ships `distrobox` out of the box:
```bash
distrobox create -n miniscratch-build -i ubuntu:22.04
distrobox enter miniscratch-build -- bash -c "
  sudo apt-get update && sudo apt-get install -y build-essential cmake ninja-build pkg-config \
    libasound2-dev libudev-dev libfreetype6-dev libfontconfig1-dev libgl1-mesa-dev \
    libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev
  ./scripts/build_steamdeck.sh
"
```

### Option C — Download from GitHub Actions CI
Grab the `MiniScratch-SteamDeck-x86_64` artifact from the **Build & Test MiniScratch** workflow (`.github/workflows/build.yml`).

---

## 2. Install into SteamOS Gaming Mode Primary UI (Zero-Root)

Copy `MiniScratch-SteamDeck-x86_64.tar.gz` to your Steam Deck (USB drive, Warpinator, or `scp`) and run in Konsole / SSH:

```bash
tar -xzf MiniScratch-SteamDeck-x86_64.tar.gz
cd MiniScratch-SteamDeck-x86_64
./install_steamdeck.sh
```

What `install_steamdeck.sh` does (100% inside `$HOME/.local/` — survives SteamOS updates):
1. Installs the native ELF binary `MiniScratch` and `launch_steamdeck.sh` (which sets `MINISCRATCH_STEAMDECK=1` and `PIPEWIRE_LATENCY=128/48000`) into `~/.local/share/MiniScratch/`.
2. Installs the SVG icon and `.desktop` launcher into `~/.local/share/applications/miniscratch.desktop`.
3. Runs `register_steam_shortcut.py` to add **MiniScratch** directly into Steam's binary `shortcuts.vdf` (backing up `shortcuts.vdf.bak` first) and writes custom Gaming Mode capsule, hero, logo, and icon artwork into `config/grid/`.

Switch back to **Gaming Mode** (or restart Steam) → **Library → Non-Steam → MiniScratch** and launch!

---

## 3. Performing with Numark MixTrack Go on Steam Deck

- **Connect Controller:** Plug your **Numark MixTrack Go** directly into the Steam Deck USB-C port (or a powered USB-C PD hub to charge simultaneously). MiniScratch auto-detects hot-plug within 0.5 s and immediately exits Demo Attract Mode.
- **4-Channel Main + Headphone Cue Audio:**
  1. Tap **`AUDIO`** in the top bar.
  2. Select **`Numark MixTrack Go Audio`**.
  3. Set **Main Out** → `Ch 1-2` (RCA speakers) and **Cue / PFL Out** → `Ch 3-4` (1/8" headphones).
  4. Tap **`TEST MAIN`** / **`TEST CUE`** to confirm independent headphone cueing & Browse-Push preset preview.
- **Touchscreen Fullscreen & Exit:** In Gaming Mode (Gamescope), MiniScratch fills the `1280×800` touchscreen borderlessly with enlarged touch controls and an **`EXIT`** button in the top-right corner to return straight to the SteamOS UI.
- **Portable Virtual Crates (`.mscratch.json`):** Copy any `.mscratch.json` crate prepared on macOS/Windows (along with its relative audio folder) into `~/.local/share/MiniScratch/` and scroll it live with the MixTrack Go Browse wheel!

To remove the Steam Library shortcut cleanly at any time:
```bash
python3 ~/.local/share/MiniScratch/register_steam_shortcut.py --uninstall
```
