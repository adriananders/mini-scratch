# MiniScratch User Guide

**Developer:** GlitchyGloomy  
**License:** GPL-3.0-or-later  
**Target Hardware:** Numark MixTrack Go (`VID 0x15E4`, `PID 0x005B`) & Class-Compliant MIDI Controllers  
**Formats & Platforms:** Standalone (macOS, Windows, Linux, Steam Deck, iOS/iPadOS) · VST3 · AU · AUv3 · Headless Appliance (`miniscratchd` for Raspberry Pi)

![MiniScratch Battle View](images/battle_view.png)

---

## Table of Contents

1. [Overview & Core Concepts](#1-overview--core-concepts)
2. [Numark MixTrack Go Hardware Reference](#2-numark-mixtrack-go-hardware-reference)
3. [Standalone App Guide (macOS, Windows & Linux)](#3-standalone-app-guide-macos-windows--linux)
4. [VST3 & AU Plugin Guide (Modes, Installation & Multi-Outs)](#4-vst3--au-plugin-guide-modes-installation--multi-outs)
5. [Major DAW Setup Guides](#5-major-daw-setup-guides)
   - [Ableton Live (11 / 12)](#51-ableton-live-11--12)
   - [Logic Pro](#52-logic-pro)
   - [Apple MainStage](#53-apple-mainstage)
   - [REAPER](#54-reaper)
   - [FL Studio](#55-fl-studio)
   - [Steinberg Cubase / Nuendo](#56-steinberg-cubase--nuendo)
   - [Bitwig Studio](#57-bitwig-studio)
   - [PreSonus Studio One](#58-presonus-studio-one)
   - [GarageBand, iOS/iPadOS (AUM / Logic for iPad) & Pro Tools Notes](#59-garageband-iosipados--pro-tools-notes)
6. [Raspberry Pi Headless Appliance Guide (`miniscratchd`)](#6-raspberry-pi-headless-appliance-guide-miniscratchd)
7. [Steam Deck Installation & Gaming Mode Guide](#7-steam-deck-installation--gaming-mode-guide)
8. [Troubleshooting & Hardware Probe (`miniscratch_probe`)](#8-troubleshooting--hardware-probe-miniscratch_probe)

---

## 1. Overview & Core Concepts

**MiniScratch** transforms the ultra-portable **Numark MixTrack Go** into both a zero-compromise **portablism scratch instrument** (inspired by the SC500 and Shinobi Fader) and a **studio-grade, DAW-recordable scratch plugin**.

Key architectural highlights:
- **Sample-Accurate Vinyl Physics & 4-Point Cubic Hermite Resampling:** Zero-jitter platter tracking with slipmat tightness, tunable tape-brake deceleration, zero-velocity sticker-drift clamping, and click-free de-clicking on cues and cuts.
- **Per-Sample Battle Crossfader:** Smoothly morphs from a razor-sharp **`0.005` (0.5%) battle cut** up to an exact **`0.500` linear crossfade**, with **Hamster** reverse polarity, **Mix Mode** (pure 2-deck equal-loudness crossfade), **per-deck `XFADE` / `THRU` routing**, **Fader Start**, and **endpoint calibration (`CAL L` / `CAL R`)**.
- **Built-in 4-Channel Audio & Cue/PFL Routing:** Use the MixTrack Go's built-in 24-bit / 48 kHz 4-channel USB soundcard for **Main Out (Ch 1–2)** and private **Headphone Cue / PFL + Crate Preview (Ch 3–4)**.
- **Portable Virtual Crates (`.mscratch.json`):** Save complete per-deck presets (audio files, hot cues, slice loops, pitch modes/scales, vinyl feel, stem mutes, `XFADE`/`THRU` routing) **plus** your Main Shared Mixer configuration, and move the same crate between macOS, Windows, iOS, Steam Deck, and Raspberry Pi. Both Standalone and Headless automatically reopen your last crate on launch.

---

## 2. Numark MixTrack Go Hardware Reference

Plug the MixTrack Go in over **USB-C** (or pair over **Bluetooth LE MIDI** using **`BLE MIDI`**). MiniScratch detects hot-plug within ~0.5 s, automatically exits the MixTrack Go's Demo Attract Lightshow, reads current physical knob/fader positions, and illuminates all hardware Mode and Deck LEDs.

### 2.1 Transport, Platter, Mixer & Shift Shortcuts

Every Shift shortcut works with **either** dedicated `SHIFT` button (`90 20` / `91 20`) **or** by holding the dual-purpose `MODE / SHIFT` button (`94 00` / `95 00`) while pressing another control (releasing `MODE` after a Shift combo will *not* cycle the pad page).

| MixTrack Go Control | Primary Action | `Shift +` Action |
|---|---|---|
| **Platter Top (Capacitive Touch)** | Vinyl scratch & hold (`JogTouch` + `JogDeltaTicks`) | `Shift + Spin`: 8× fast track scrub |
| **Platter Outer Rim (Untouched)** | Pitch bend while playing; cue-jog scrub when paused | `Shift + Spin`: 8× fast track scrub |
| **Crossfader** | Battle cut or pure 2-deck Mix crossfade | — |
| **Pitch Fader** | Tempo / Octave pitch (14-bit center detent; UP = slower, DOWN = faster unless `INV` enabled) | — |
| **Filter Knob** | Bipolar ZDF LPF/HPF Color Filter (or Low-Shelf Bass EQ when `LOW` is active) | — |
| **Channel Level Knob** | Deck 1 / Deck 2 post-FX channel gain | — |
| **Main Level Knob** | Master output gain (`MAIN` slider) | — |
| **Cue Level Knob** | Headphone Cue / PFL output gain (`CUE` slider) | **`Shift + Cue Knob`**: Adjust **Crossfader Cut-In** (`0.005` razor cut → `0.500` linear crossfade) without changing headphone volume! |
| **Left Headphone (Deck 1 PFL)** | Toggle Deck 1 pre-fader headphone cue | **`Shift + Left Headphone`**: Toggle **Hamster** reverse crossfader |
| **Right Headphone (Deck 2 PFL)** | Toggle Deck 2 pre-fader headphone cue | **`Shift + Right Headphone`**: Toggle **Mix Mode** (pure 2-deck equal-loudness crossfade) |
| **Play / Pause** | Start / tape-brake stop deck | **`Shift + Play`**: Stutter Play from active cue |
| **Cue** | Preview from temp cue (paused) or stop & return to cue (playing); exits Slice Loop | **`Shift + Deck 1 Cue`**: Groove Anchor Sync · **`Shift + Deck 2 Cue`**: Toggle **24-bit WAV Recording** |
| **Sync** | Beat-sync deck BPM to host/master tempo | **`Shift + Sync`**: Cycle pitch range presets |
| **Acapella** | Isolate vocals (4-stem folder or Mid-Side fallback) | **`Shift + Acapella`**: Toggle **Hamster** (alias) |
| **Instrumental** | Mute vocals / keep beat | **`Shift + Instrumental`**: Toggle **Jog Reverse** |
| **Browse Wheel (Turn)** | Scroll presets inside the active Virtual Crate | — |
| **Browse Wheel (Push)** | Toggle private headphone audio preview of highlighted preset | **`Shift + Browse Push`**: Toggle **Flip Mode** (swaps physical Left/Right decks for left-handed / turntable ergonomics) |
| **Load 1 / Load 2** | Load highlighted crate preset onto Deck 1 / Deck 2 *(Double-tap: **Instant Doubles** clone from opposite deck!)* | **`Shift + Load 1`**: Toggle Filter ↔ Low EQ · **`Shift + Load 2`**: Load random crate preset to Deck 1 |
| **Fade FX** | Arm/disarm crossfader-driven Fade FX | **`Shift + Fade FX`**: Cycle Fade FX preset (Echo-Out → HPF Wash → Gate Roll → Vinyl Brake) |

### 2.2 The 4 Performance Pad Pages & Mode Indicator LEDs

Tap **`MODE`** on either deck to cycle the 4 hardware pad pages. The MixTrack Go's 4 physical Mode Indicator LEDs automatically align on startup and stay synced on every tap:

| Mode LED | Page | Pad 1–4 Normal Press | `Shift + Pad 1–4` |
|---|---|---|---|
| **LED 1** | **CUES** (`HotCues`) | Jump to / set Hot Cue 1–4 *(exits active Slice Loop)* | **Lock Single-Pad Slice Loop** (loops only that cue slice, even across Play/Pause tape-stops!) |
| **LED 2** | **LOOPS** (`LoopsGo`) | Toggle Auto-Loop (`1/4`, `1/2`, `1`, `2` beats) | Cycle Loop Bank (Small / Normal / Large) |
| **LED 3** | **PAD FX** (`PadFxGo`) | Momentary FX: P1 Transformer Gate · P2 Dub Echo 1/2 · P3 Vinyl Brake · P4 Lo-Fi Crackle | Alternate FX layer (P1 1/16 BPM Chopper · P2 Echo-Out) |
| **LED 4** | **STEMS** (`Stems`) | Mute/Unmute Vocals / Drums / Bass / Melody *(lit = active, off = muted)* | Solo stem |

### 2.3 Screen-Free Headphone PFL Confirmation Chirps

In both Standalone and Headless (`miniscratchd`) rigs, state toggles emit subtle private confirmation tones on the **Headphone PFL** bus only (never leaking to Main PA):

| Action | Headphone Chirp Pattern |
|---|---|
| **Boot Ready / USB Hot-Plug** | 2 high chirps (`1175 Hz` / `1320 Hz`) |
| **Preset Loaded to Deck 1 / Deck 2** | 1 crisp chirp (`1046 Hz` D1 / `784 Hz` D2) |
| **Hamster Toggle** (`Shift + Left Headphone`) | 2 chirps = ON · 1 chirp = OFF (`660 Hz`) |
| **Mix Mode Toggle** (`Shift + Right Headphone`) | 2 chirps = ON · 1 chirp = OFF (`880 Hz`) |
| **Flip Mode Toggle** (`Shift + Browse Push`) | 2 chirps (`880 Hz`) |
| **Jog Reverse Toggle** (`Shift + Inst`) | 2 chirps = ON · 1 chirp = OFF (`740 Hz`) |
| **Fade FX Preset Cycle** (`Shift + Fade FX`) | 1–4 chirps indicating preset index (`1046 Hz`) |
| **WAV Recording Start / Stop** | 1 high chirp (`1320 Hz`) = REC ON · 2 low chirps (`660 Hz`) = SAVED |

---

## 3. Standalone App Guide (macOS, Windows & Linux)

### 3.1 Launching Standalone

- **macOS:** Open `MiniScratch.app` (from `build/MiniScratch_artefacts/Release/Standalone/MiniScratch.app` or `/Applications`).
- **Windows:** Launch `MiniScratch.exe` (from `build\MiniScratch_artefacts\Release\Standalone\`).
- **Linux / Steam Deck:** Run `MiniScratch` (see [Section 7](#7-steam-deck-installation--gaming-mode-guide) for Steam Deck).

Both decks launch paused in **HID / Direct Mode** with your last opened Virtual Crate (or the built-in 4-preset starter crate on first run) loaded and ready.

### 3.2 Configuring 4-Channel Main & Headphone Cue (PFL) Audio

Click **`AUDIO`** in the top bar to open the **Audio Interface & Main / Cue Output Routing** dialog:

![Audio Interface and Main/Cue Output Routing Dialog](images/audio_routing.png)

1. Choose your audio output device (e.g., **`Numark MixTrack Go Audio`** on macOS/Linux, or WASAPI/ASIO 4-ch output on Windows).
2. Set **Sample Rate** to **`48000 Hz`** and **Buffer Size** to **`64` or `128 samples`** (~1.3–2.7 ms latency) for razor-tight scratch response.
3. Click **`ENABLE ALL OUTPUT CHANNELS`** if channels 3–4 aren't yet active.
4. Set:
   - **MAIN OUT (PA / SPEAKERS):** `Ch 1–2` (1/8" Main Out on MixTrack Go)
   - **CUE / PFL OUT (HEADPHONES):** `Ch 3–4` (1/8" Headphone Out on MixTrack Go)
5. Click **`TEST MAIN`** and **`TEST CUE`** to verify independent PA and headphone outputs.
   - When a separate Cue/PFL pair is active, the **`CUE`** slider (and hardware `CUE LEVEL` knob) controls headphone volume independently of **`MAIN`**, and **Browse Preview** plays privately in your headphones without bleeding into Main Out.
   - On a 2-channel laptop speaker output (`Cue Out = None`), Browse Preview monitors through Main Out instead.

### 3.3 Battle View, Per-Deck Preset Bays & Mix Mode

#### Battle Cut Mode (Default)
In **Battle View** (top screenshot), each deck sits on its own anodized panel flanking the **Main Battle Mixer**:
- **Top Virtual Crate Strip:** Mirrors the hardware Browse wheel (`<` / `>`, `PREVIEW`, `LOAD D1`, `LOAD D2`).
- **Deck Header:** Track name, live BPM badge, `PFL` headphone toggle, and `LOAD` file picker (supports `.wav`, `.aif`, `.mp3`, `.flac`, `.ogg`, or `.stems/` folders).
- **Color-Coded Waveform & Platter:** RGB spectral waveform with 4 hot-cue flags, spinning vinyl platter with white sticker marker, Filter knob, Channel Level knob, and turntable-oriented vertical Pitch Fader (UP = slower, DOWN = faster).
- **Per-Deck Preset Settings Bay (2 compact rows below each deck's pads):** Every deck owns completely independent settings:
  - **Row 1 (Pitch):** `%` / `OCT` mode toggle · range dropdown (`±6%`..`±100%` or `±1`..`±6 Oct`) · **`SNAP`** fretted scale quantizer · 13 scales/chords (`Chromatic`, `Major`, `Minor`, `Pentatonic`, `Blues`, `Phrygian`, `Dorian`, `Major/Minor/Dom7 Chords`, etc.) · **`INV`** pitch polarity swap.
  - **Row 2 (Vinyl & Routing):** **`SLIP`** slipmat tightness · **`STOP`** tape-brake stop time (`0.02s–4.0s`) · **`REV`** jog reverse · **`LOW`** Low-EQ vs Filter mode · **`LOOP`** whole-track loop · **`XFADE`** (orange/blue = routed through crossfader, off = `THRU` passthrough!).
- **Main Battle Mixer (Center Lane — Shared Console Controls Only):**
  - Dual 16-segment LED VU meters + real-time **Crossfader Curve Oscilloscope** showing exact Deck 1 (blue) and Deck 2 (orange) gain curves, live crossfader cursor, and **`D1 THRU` / `D2 THRU`** or **`MIX MODE`** badges.
  - **`MAIN`** (emerald), **`CUE`** (cyan), and **`CUT-IN`** (magenta, `0.005` razor battle cut → `0.500` pure linear crossfade) sliders.
  - **`HAMSTER`**, **`MIX`**, **`FADER ST`**, **`FADE FX`**, **`CAL L`**, **`FX TYPE`**, **`CAL R`**, and the Battle Crossfader.

#### Pure 2-Deck Mix Mode (`MIX`)
Enable **`MIX`** (or press **`Shift + Right Headphone`** on the MixTrack Go) to switch from Battle Cut to pure 2-deck DJ crossfading between Deck 1 (left) and Deck 2 (right):

![MiniScratch Mix Mode View with Constant-Power Crossfade and Octave Pitch](images/mix_mode_view.png)

- In **Mix Mode**, Deck 1 and Deck 2 blend with **constant-power equal-loudness mixing** (`g1² + g2² = 1.0`) at low/mid `CUT-IN` settings, smoothly morphing into a pure linear crossfade at `CUT-IN = 0.500`.
- Notice Deck 1 in the screenshot above is also set to **`OCT` (`±2 Oct`)** with **`SNAP`** and **`Phrygian`** scale enabled for melodic scratch tone-play!

### 3.4 Virtual Crate & Deck Preset Editor

Click **`CRATE / PRESETS`** in the top bar to manage your live setlist and edit individual deck presets:

![Virtual Crate and Deck Preset Editor](images/crate_editor.png)

- **Left Column (Virtual Crate Queue):**
  - **`NEW`**, **`OPEN`**, **`SAVE`**, **`SAVE AS`**: Manage `.mscratch.json` crate files.
  - **Whole-Crate Persistence:** Clicking **`SAVE`** (or **`SAVE AS`**) saves all presets, active Deck 1/2 preset assignments, **and** your complete **Main Battle Mixer shared configuration** (`MAIN`, `CUE`, `CUT-IN`, `HAMSTER`, `MIX`, `FADER ST`, `FLIP`, `FADE FX`, crossfader calibration).
  - **Automatic Last-Crate Reopen:** Both Standalone and Headless (`miniscratchd`) remember the last opened/saved crate in `miniscratch.json` and automatically reload it on next launch.
  - **`+ NEW`**, **`CAP D1`**, **`CAP D2`**, **`UP`**, **`DN`**, **`DEL`**: Create blank presets, capture the live state of Deck 1 or Deck 2 straight into the crate, reorder your setlist, or delete presets.
- **Right Column (Deck Preset Editor):**
  - Click anywhere on the large interactive waveform to set **`SET C1`**–**`SET C4`** hot cues, rename pad labels (`C1 AHH`, `C2 FRESH`, etc.), set an initial **Slice Loop**, choose **Audio Source** (built-in generators or external WAV/AIFF/MP3/FLAC/OGG/`.stems/`), dial in per-deck Pitch, Slipmat, Stop Brake, Level, Filter, **`XFADE`**, **`JOG REV`**, **`LOW EQ`**, and initial 4-stem mute states, then click **`SAVE PRESET`**, **`SAVE & LOAD D1`**, or **`SAVE & LOAD D2`**.

### 3.5 Recording 24-Bit WAV & Bluetooth LE MIDI

- **Session Recording:** Click **`REC WAV`** (or press **`Shift + Deck 2 Cue`**) to capture the Main stereo mix as an uncompressed 24-bit WAV into `~/Library/MiniScratch/Recordings/` (macOS), `%APPDATA%\MiniScratch\Recordings\` (Windows), or `~/.local/share/MiniScratch/Recordings/` (Linux/Steam Deck).
- **Bluetooth LE MIDI:** Click **`BLE MIDI`** (macOS / iOS) to pair the MixTrack Go wirelessly over Bluetooth LE when running off battery power.

---

## 4. VST3 & AU Plugin Guide (Modes, Installation & Multi-Outs)

### 4.1 Plugin Installation Locations

Copy the built plugin bundles from `build/MiniScratch_artefacts/Release/` to your OS's standard plugin folder (then rescan plugins in your DAW):

| Platform | Format | Standard Installation Path |
|---|---|---|
| **macOS** | **VST3** | `/Library/Audio/Plug-Ins/VST3/MiniScratch.vst3` *(or `~/Library/Audio/Plug-Ins/VST3/`)* |
| **macOS** | **AU** | `/Library/Audio/Plug-Ins/Components/MiniScratch.component` *(or `~/Library/Audio/Plug-Ins/Components/`)* |
| **Windows** | **VST3** | `C:\Program Files\Common Files\VST3\MiniScratch.vst3` |
| **Linux** | **VST3** | `~/.vst3/MiniScratch.vst3` *(or `/usr/lib/vst3/`)* |
| **iOS / iPadOS** | **AUv3** | Built & deployed via `./scripts/build_ios.sh` + Xcode (automatically registers AUv3 with AUM, Logic Pro for iPad, Cubasis, Loopy Pro) |

> **Look for vendor `GlitchyGloomy` → `MiniScratch`** in your DAW's plugin browser.

### 4.2 Input Modes Inside a DAW: `MIDI (DAW RECORD)` vs `HID / DIRECT`

Click the **`MODE:`** button in MiniScratch's top bar to switch modes on the fly:

| Mode | How Hardware Reaches MiniScratch | Best Used For |
|---|---|---|
| **`MODE: MIDI (DAW RECORD)`** *(Plugin Default)* | Receives MIDI from the DAW track (supports **both** Channel-1 Canonical Scratch-MIDI and raw multi-channel MixTrack Go MIDI) and keeps the MixTrack Go LED output active | **Recording deterministic, editable scratch MIDI clips** directly onto a DAW track and playing them back sample-accurately across any buffer size! |
| **`MODE: HID / DIRECT`** | Opens the Numark MixTrack Go directly via OS USB MIDI/HID, completely bypassing the DAW's MIDI router | **Zero-setup live jamming & recording live audio** inside any DAW (including Ableton Live without needing the MIDI Bridge app!) |

### 4.3 Plugin Multi-Output Audio Bus Map

MiniScratch exposes **4 stereo output buses** to VST3, AU, and AUv3 hosts:

| Bus Index | Stereo Channels | Bus Name | Signal Routed |
|---|---|---|---|
| **Bus 0** *(Default)* | `1–2` | **Main Out** | Master crossfaded mix (Main Level + Main cues) |
| **Bus 1** *(Optional)* | `3–4` | **Headphone PFL** | Pre-fader cued deck(s) + Browse Preview + private PFL audio chirps scaled by **`CUE`** level |
| **Bus 2** *(Optional)* | `5–6` | **Deck 1 Iso** | Post-fader isolated Deck 1 scratch audio (for separate DAW EQ, reverb, delay, or stem printing) |
| **Bus 3** *(Optional)* | `7–8` | **Deck 2 Iso** | Post-fader isolated Deck 2 beat/scratch audio |

---

## 5. Major DAW Setup Guides

### 5.1 Ableton Live (11 / 12)

> **Why Ableton Live is special:** On standard MIDI tracks, Ableton Live flattens all incoming MIDI channels to Channel 1 *and* deduplicates repeated identical CC values in VST3 (`IMidiMapping`). Because the MixTrack Go platter sends repeated identical relative ticks on CC 6 (`B0 06 01, 01, 01...`), routing raw MixTrack Go MIDI directly into an Ableton track causes the platters to stall while buttons/knobs still work.

You have **two clean, 100%-working Ableton workflows**:

#### Workflow A — DAW-Recordable MIDI Mode with `MiniScratch MIDI Bridge.app` (Recommended for Recording Scratch MIDI Clips)

![MiniScratch MIDI Bridge Standalone App](images/midi_bridge.png)

1. **Launch `MiniScratch MIDI Bridge.app`** (from `build/MiniScratchMidiBridge_artefacts/Release/Standalone/MiniScratch MIDI Bridge.app`).
   - Confirm **`HARDWARE IN`** detects `Numark MixTrack Go` (green) and **`CANONICAL OUT`** shows **`MiniScratch Canonical MIDI (Virtual Port Active)`** (cyan).
   - Spin a platter to watch **`LIVE ACTIVITY`** confirm ticks are translating into Channel-1 Canonical 14-bit Pitch Bend (Deck 1) and dithered CC 2/34 (Deck 2).
2. **Configure Ableton MIDI Preferences (`Cmd+,` → Link, Tempo & MIDI):**
   - Under **Input**, enable **`Track`** for **`MiniScratch Canonical MIDI`**.
   - **Disable `Track`** for raw **`Numark MixTrack Go`** (prevents double-triggering).
3. **Load MiniScratch (`VST3` or `AU`):**
   - Drop **`GlitchyGloomy → MiniScratch`** onto a MIDI Track.
   - Leave MiniScratch in **`MODE: MIDI (DAW RECORD)`**.
   - On the track's I/O strip, set **MIDI From** → **`MiniScratch Canonical MIDI`**, **Monitor** → **`In`** (or arm the track with **`Auto`**).
4. **Record & Edit Scratch Clips:** Hit Record in Ableton! Your scratches record as smooth 14-bit Pitch Bend + CC 1/33 crossfader + Hot Cue notes on a single track, and play back bit-deterministically at any buffer size.

#### Workflow B — Instant Live Jamming / Audio Recording (`HID / DIRECT` Mode)
- If you want to jam immediately or print **audio** (not MIDI clips) without running the Bridge app, simply click **`MODE: HID / DIRECT`** inside the MiniScratch plugin in Ableton, route a new Audio Track's **Audio From** to your MiniScratch track, and record audio directly!

#### Multi-Output Routing in Ableton Live (Headphone PFL & Deck 1/2 Iso Stems)
1. Click the **`I-O`** button on the right edge of Ableton's mixer to show routing strips.
2. Create an Audio Track (`Cmd+T` / `Ctrl+T`) for each auxiliary bus you want:
   - **Headphone Cue Track:** **Audio From** → your MiniScratch MIDI track → lower dropdown: **`Headphone PFL (3/4)`** → set **Monitor** to **`In`** → set **Audio To** → **`Ext. Out` `3/4`** (your headphone outputs, bypassing Master!).
   - **Deck 1 Iso / Deck 2 Iso Tracks:** **Audio From** → MiniScratch track → **`Deck 1 Iso (5/6)`** or **`Deck 2 Iso (7/8)`** → set **Monitor** to **`In`** (or arm to record isolated scratch stems!).

---

### 5.2 Logic Pro

Logic Pro uses **Audio Units (AU)** and natively preserves multi-channel MIDI without VST3 CC-6 deduplication, so **both raw MixTrack Go MIDI and `MiniScratch MIDI Bridge.app` work cleanly**.

1. **Instantiate MiniScratch (Multi-Output AU):**
   - Create a **Software Instrument** track (`Option+Cmd+S`).
   - In the Channel Strip Inspector, click the **Instrument** slot → **`AU Instruments → GlitchyGloomy → MiniScratch → Multi-Output`** *(or `Stereo` if you only need Main Out)*.
2. **MIDI Setup & Recording:**
   - Leave MiniScratch in **`MODE: MIDI (DAW RECORD)`**.
   - In the Track Inspector (left), set **MIDI In Port** to **`Numark MixTrack Go`** (or **`MiniScratch Canonical MIDI`** if using the Bridge app for clean Channel-1 MIDI clips) and **MIDI In Channel** to **`All`**.
   - Arm the track (**`R`**) and record — Logic captures your platter scratches, fader cuts, and cues cleanly.
3. **Break Out PFL Headphones & Deck 1/2 Iso to Aux Strips:**
   - Open the Mixer (`Cmd+2`).
   - Click the **`+`** button at the bottom-right of the MiniScratch channel strip up to 3 times to create Aux channels:
     - **Aux 1 (`MiniScratch 3–4`):** `Headphone PFL` — change its Output slot from `Stereo Out` to **`Output 3–4`** to feed your headphones privately!
     - **Aux 2 (`MiniScratch 5–6`):** `Deck 1 Iso` — apply separate Logic EQ, Tape Delay, or compression just to your scratches.
     - **Aux 3 (`MiniScratch 7–8`):** `Deck 2 Iso` — process your beat deck independently.

---

### 5.3 Apple MainStage

MainStage passes raw CoreMIDI events straight to Audio Units, making it a rock-solid live stage host for MiniScratch.

1. **Assign Hardware in Layout Mode:**
   - Click **`Layout`** at the top center.
   - Drag a **Keyboard** (or generic MIDI controller object) onto the workspace and select it.
   - In the **Screen Control Inspector** (left) → **Hardware Input**, set **MIDI Port** to **`Numark MixTrack Go`** and **Channel** to **`All`** (or click **`Assign`** and move a control on the MixTrack Go, then click **`Assign`** again to finish).
2. **Route to MiniScratch AU in Edit Mode:**
   - Click **`Edit`** and select your Patch.
   - Add a **Software Instrument** channel strip (`+`) and load **`AU Instruments → GlitchyGloomy → MiniScratch`** (`Stereo` or `Multi-Output`).
   - Select the channel strip → bottom **Channel Strip Inspector** → **`MIDI Input`** tab → set **Keyboard** to your assigned MixTrack Go controller.
   - Keep MiniScratch in **`MODE: MIDI (DAW RECORD)`** (or switch to **`HID / DIRECT`** if you prefer direct USB control independent of MainStage patches).
3. **Stage Monitoring (4-Ch Output):**
   - For Multi-Output AU, click **`+`** on the MiniScratch strip in the MainStage Mixer to create an Aux for **`Headphone PFL (3–4)`** and route that Aux's output to **`Output 3–4`** (your MixTrack Go or stage interface headphones).

---

### 5.4 REAPER

REAPER offers native multi-channel MIDI preservation (`All → All`) and one-click multi-output routing for both **VST3** and **AU**.

1. **Enable Hardware MIDI Input:**
   - Open **Preferences (`Cmd+,` / `Ctrl+P`) → Audio → MIDI Devices**.
   - Double-click **`Numark MixTrack Go`** (or **`MiniScratch Canonical MIDI`** via the Bridge app) and enable **`Enabled`** (for MIDI input).
2. **Insert MiniScratch & Auto-Build Multi-Out Routing:**
   - Right-click the Track Control Panel → **`Insert virtual instrument on new track...`** → choose **`VST3i: MiniScratch (GlitchyGloomy)`** (or **`AUi`** on macOS).
   - When REAPER prompts *"Build routing confirmation?"*, click **Yes** — or click **No** and later right-click `MiniScratch` in the FX window → **`Build multichannel routing for output of selected FX`**.
   - REAPER automatically creates stereo tracks for **Main Out (1/2)**, **Headphone PFL (3/4)**, **Deck 1 Iso (5/6)**, and **Deck 2 Iso (7/8)**.
   - On the **Headphone PFL** track, click **`ROUTE`**, uncheck **Master send**, and add a **Hardware Output** to **`Output 3 / 4`** for private headphone cueing.
3. **Record Scratch MIDI:**
   - Set the MiniScratch track's input to **`Input: MIDI → Numark MixTrack Go → All Channels`** (or `MiniScratch Canonical MIDI`), enable **Record Monitoring**, arm the track, and record!
   - *(Tip for VST3 on Windows/macOS: if you notice any relative-CC thinning on raw VST3 CC 6, either load the **AU** on macOS or route through **`MiniScratch MIDI Bridge.app`** / **`HID / DIRECT`** mode.)*

---

### 5.5 FL Studio

1. **Scan & Load VST3:**
   - Open **Options → Manage Plugins → Find installed plugins** and load **`MiniScratch`** (`GlitchyGloomy`) onto a Channel Rack slot.
2. **Route Hardware MIDI Input:**
   - Open **Options → MIDI Settings** (`F10`), enable **`Numark MixTrack Go`** (or **`MiniScratch Canonical MIDI`** when using the Bridge app), and assign it an explicit **Port** number (e.g., **`Port 1`**).
   - Open MiniScratch's **Plugin Wrapper Settings** (top-left **Gear** icon → **Settings** tab) and set **MIDI Input Port** to **`1`** (matching MIDI Settings).
   - Leave MiniScratch in **`MODE: MIDI (DAW RECORD)`** (or use **`MODE: HID / DIRECT`** for instant hardware play without configuring MIDI ports).
3. **Route Multi-Outputs to Mixer Inserts:**
   - Route the MiniScratch Channel to a clean Mixer Track (e.g., **Insert 10**, leaving Inserts 11–13 open).
   - Open MiniScratch's **Wrapper Settings → Processing** tab → click **`Auto map outputs`**.
   - FL Studio automatically maps:
     - `Main Out` → Insert 10 (`--`)
     - `Headphone PFL` → Insert 11 (`+1`) — unroute from Master and set its **External Output** (bottom-right of Mixer) to **`Out 3–4`** for private headphone cueing!
     - `Deck 1 Iso` → Insert 12 (`+2`)
     - `Deck 2 Iso` → Insert 13 (`+3`)

---

### 5.6 Steinberg Cubase / Nuendo

1. **Load MiniScratch VST3:**
   - Add an **Instrument Track** (or open **VST Instruments (`F11`) → Add Rack Instrument**) and select **`GlitchyGloomy → MiniScratch`**.
2. **Activate Multi-Outputs:**
   - In the **Studio → VST Instruments (`F11`)** right-zone panel, click the **Activate Outputs** icon (`[→`) next to `MiniScratch`.
   - Enable **`Headphone PFL`**, **`Deck 1 Iso`**, and **`Deck 2 Iso`**. Each immediately appears as its own stereo channel in the MixConsole (`F3`).
   - Route **`Headphone PFL`** to your Control Room / Studio Cue output or hardware **`Out 3–4`**.
3. **MIDI Input & Recording:**
   - In the Track Inspector, set **Input Routing** to **`Numark MixTrack Go`** (or **`MiniScratch Canonical MIDI`** via the Bridge app for VST3-dedup-safe Canonical Pitch Bend platters) and **Channel** to **`Any`**.
   - Enable **Monitor** and **Record Enable**, keep MiniScratch in **`MODE: MIDI (DAW RECORD)`**, and record!

---

### 5.7 Bitwig Studio

1. **Load MiniScratch VST3:**
   - Create an **Instrument Track** and add **`MiniScratch`** (`GlitchyGloomy`).
2. **Expose Multi-Out Chains:**
   - In the MiniScratch device header at the bottom panel, click the **Show/Hide Multi-Out Chains** icon (`»` double arrow) → click **`Add Missing Chains`**.
   - Bitwig creates sub-chains for **`Headphone PFL`**, **`Deck 1 Iso`**, and **`Deck 2 Iso`** right inside the mixer, where you can add per-deck FX or route `Headphone PFL` directly to hardware **`Out 3–4`**.
3. **MIDI Input & Recording:**
   - In **Settings → Controllers**, add a **Generic MIDI Keyboard** pointing to **`MiniScratch Canonical MIDI`** (when running `MiniScratch MIDI Bridge.app` on macOS/Linux) or **`Numark MixTrack Go`**.
   - Select that input on your Instrument Track, leave MiniScratch in **`MODE: MIDI (DAW RECORD)`**, arm, and record! *(Or click **`MODE: HID / DIRECT`** inside MiniScratch for instant zero-config hardware scratching.)*

---

### 5.8 PreSonus Studio One

1. **Add Hardware Controller:**
   - Open **Studio One → Options / Settings → External Devices → Add... → New Keyboard**.
   - Set **Receive From** to **`Numark MixTrack Go`** (or **`MiniScratch Canonical MIDI`** via the Bridge app) and check **All** MIDI channels.
2. **Load MiniScratch & Expand Multi-Outputs:**
   - Drag **`MiniScratch`** (`VST3` or `AU` under `GlitchyGloomy`) onto the Arrange view to create an Instrument Track.
   - Open the **Mix Console (`F3`)**, click the **Instruments** tab on the far left of the console, click **`MiniScratch`**, and check **`Headphone PFL`**, **`Deck 1 Iso`**, and **`Deck 2 Iso`** to expand them onto individual mixer channels.
   - Route **`Headphone PFL`** to a separate Cue Mix / hardware **`Out 3–4`**.
3. **Record:** Set the track's MIDI input to your added MixTrack Go / Canonical MIDI device, arm, monitor, and record in **`MODE: MIDI (DAW RECORD)`**.

---

### 5.9 GarageBand, iOS/iPadOS & Pro Tools Notes

- **GarageBand (macOS):** Loads the **AU** plugin (`GlitchyGloomy → MiniScratch`) on a Software Instrument track (Stereo Main Out). Set **MIDI Mode** or **HID / Direct Mode** in MiniScratch's top bar.
- **iOS / iPadOS (Standalone + AUv3 in AUM, Logic Pro for iPad, Cubasis, Loopy Pro):**
  1. Generate & open the Xcode project on macOS with `./scripts/build_ios.sh`, select your free Apple ID Personal Team or Developer Team for both `MiniScratch_Standalone` and `MiniScratch_AUv3`, and deploy to your iPhone/iPad.
  2. Connect the MixTrack Go via USB-C (4-ch Audio + MIDI) or tap **`BLE MIDI`** inside MiniScratch for wireless battery-powered scratching!
- **Avid Pro Tools:** MiniScratch builds **VST3**, **AU**, and **AUv3** (native AAX is not bundled). To use MiniScratch inside Pro Tools, host the VST3/AU via an AAX plugin wrapper (such as Blue Cat's PatchWork or DDMF Metaplugin) or run Standalone MiniScratch routed over virtual audio (BlackHole / Loopback).

---

## 6. Raspberry Pi Headless Appliance Guide (`miniscratchd`)

Turn a **Raspberry Pi Zero 2 W, Pi 4, or Pi 5** + a **USB-C power bank** + **Numark MixTrack Go** into a self-contained, zero-display, battery-powered portablism scratch rig (SC500-style!).

### 6.1 Hardware Requirements
- Raspberry Pi Zero 2 W, Pi 4, or Pi 5 running **Raspberry Pi OS Lite (64-bit recommended)**
- Numark MixTrack Go connected via USB
- Powered USB hub / OTG splitter (if powering Pi + MixTrack Go + USB flash drive together)
- Optional: FAT32 / exFAT USB flash drive containing your scratch sentences, beats, `.stems/` folders, and `.mscratch.json` crates

### 6.2 Installation Options (Raspberry Pi Imager, Prebuilt ARM64 Packages, or Source Build)

#### Option A: All-in-One Turnkey SD Card Image for Raspberry Pi Imager (Recommended)

Every GitHub Release includes **`MiniScratch-RaspiOS-arm64.img.xz`** — a ready-to-boot 64-bit Raspberry Pi OS image preinstalled with `miniscratchd` (auto-started at real-time FIFO priority 90), the Embedded Web UI (`:8080`), USB stick auto-mount rules, **plus** the ARM64 Standalone GUI apps (`/usr/local/bin/MiniScratch`) and individual VST3 plugins (`/usr/lib/vst3/MiniScratch.vst3`):

1. Download **`MiniScratch-RaspiOS-arm64.img.xz`** from the latest GitHub Release.
2. Open **Raspberry Pi Imager** on macOS, Windows, or Linux.
3. Click **Choose Device** → select your Raspberry Pi (Pi 3B+, Pi 4, Pi 5, Pi Zero 2 W, CM4, or CM5).
4. Click **Choose OS** → scroll to **Use custom** → select `MiniScratch-RaspiOS-arm64.img.xz`.
5. Click **Choose Storage** → select your microSD card → click **Next**.
6. *(Recommended)* Click **Edit Settings** (**OS Customisation**) to set your Wi-Fi network, hostname (e.g., `miniscratch`), SSH access, and any custom username/password — `miniscratchd` runs under a dedicated `miniscratch` system service account, so it works out of the box with **any** username you choose!
7. Click **Write**, insert the microSD card into your Pi, connect your **Numark MixTrack Go** via USB, and power on. After ~15–20 seconds you will hear the 2-chirp boot-ready chime in your headphones and can open `http://<hostname>.local:8080`.

#### Option B: Install Prebuilt ARM64 VST3 Plugins or Standalone on Existing Raspberry Pi OS (64-bit)

If you already run Raspberry Pi OS (64-bit Bookworm or Trixie) with REAPER, Ardour, Carla, or a desktop environment:

```bash
# Individual ARM64 VST3 plugins (MiniScratch.vst3 + MiniScratch MIDI Bridge.vst3)
tar -xzf MiniScratch-Raspi-arm64-VST3-Plugins.tar.gz
cd MiniScratch-Raspi-arm64-VST3-Plugins
./install_vst3.sh            # installs to ~/.vst3 (or pass --system for /usr/lib/vst3)

# Standalone GUI + MIDI Bridge + miniscratchd Headless Daemon + miniscratch_probe
tar -xzf MiniScratch-Raspi-arm64-Standalone.tar.gz
cd MiniScratch-Raspi-arm64-Standalone
./install_raspi.sh           # pass --no-service if you only want Standalone GUI without boot daemon
```

#### Option C: Build From Source Directly on the Raspberry Pi

SSH into your Raspberry Pi, clone the repository, and run the turnkey source installer:

```bash
git clone https://github.com/adriananders/mini-scratch.git ~/mini-scratch
cd ~/mini-scratch
chmod +x packaging/raspi/setup_pi.sh scripts/build_raspi_headless.sh
./packaging/raspi/setup_pi.sh
```

What `setup_pi.sh` installs automatically:
1. Installs minimal zero-X11 build dependencies (`build-essential`, `cmake`, `ninja-build`, `pkg-config`, `libasound2-dev`, `libudev-dev`).
2. Compiles **`miniscratchd`** and **`miniscratch_probe`** with `-DMINISCRATCH_HEADLESS=ON` (zero GUI/X11 overhead, ARM NEON `-O3` optimizations).
3. Provisions a dedicated `miniscratch` system user in group `audio` (works with any Raspberry Pi Imager login username) and installs binaries into `/usr/local/bin/`.
4. Installs `/etc/udev/rules.d/99-mixtrack-go.rules` (non-root USB/HID permissions for Numark VID `0x15E4` + automatic FAT32/exFAT USB stick mount to `/media/usb`) and `/etc/security/limits.d/99-miniscratch-rt.conf`.
5. Installs and enables `/etc/systemd/system/miniscratchd.service` with **real-time `SCHED_FIFO` priority 90** (`CPUSchedulingPolicy=fifo`, `LimitMEMLOCK=infinity`, `Nice=-15`).

Start the daemon immediately (or reboot):
```bash
sudo systemctl start miniscratchd
sudo systemctl status miniscratchd
```

### 6.3 USB Flash Drive Folder Layout & Automatic Crate Reopen

Format any USB stick as **FAT32** or **exFAT** with the following optional structure (mounts automatically to `/media/usb`):

```text
/media/usb/
├── my_gig.mscratch.json   # Virtual Crate exported from Desktop (auto-reopened if saved in miniscratch.json!)
├── samples/               # Scratch sentences (.wav, .aif, .mp3, .flac, .ogg)
├── beats/                 # Looper / boom-bap beats
├── stems/                 # 4-stem folders (vocals.wav, drums.wav, bass.wav, other.wav)
├── recordings/            # 24-bit WAV session recordings written by Shift + Deck 2 Cue
└── miniscratch.json       # Optional config (cutInLag, hamster, mixMode, lastCratePath, webUiPort)
```

- When `miniscratchd` boots, it automatically reopens `lastCratePath` from `miniscratch.json` (or `default_crate.mscratch.json`, or passes a specific crate via `--crate /media/usb/my_gig.mscratch.json`), applies the crate's saved **Main Shared Mixer config**, loads active Deck 1/2 presets, opens the 4-channel MixTrack Go ALSA audio device (`Ch 1–2` Main Out, `Ch 3–4` Headphone PFL), and plays a **2-chirp boot-ready chime** in your headphones!
- **Screen-free live tuning:** Use **`Shift + Cue Knob`** to dial crossfader Cut-In (`0.005..0.500`), **`Shift + Left Headphone`** to toggle Hamster, **`Shift + Right Headphone`** to toggle Mix Mode, **Browse Wheel** to scroll presets, **Browse Push** to preview privately in headphones, and **`Load 1` / `Load 2`** to load decks — zero screen required!

### 6.4 Embedded Companion Web UI (`:8080`)

From any phone, tablet, or laptop on the same Wi-Fi/hotspot, open:

```text
http://<pi-hostname>.local:8080
```

![Raspberry Pi Headless Companion Web UI](images/headless_web_ui.png)

Use the lightweight dark Web UI to view live status, trigger **Random Sample**, start/stop **24-bit WAV Recording**, calibrate **`Cal L` / `Cal R`**, sweep **Cut-In** and **Slipmat**, and toggle **Hamster**, **Mix**, **D1 Xfade**, **D2 Xfade**, and **Fader St** (changes persist automatically to `miniscratch.json`).

### 6.5 Headless CLI Flags & Smoke Test

```bash
# Quick offline DSP boot check (verifies binary, crate loading & audio rendering)
miniscratchd --smoke-test

# Run manually with a custom library folder, crate, audio device, or HTTP port
miniscratchd --library /media/usb --crate /media/usb/battle.mscratch.json --port 8080 --audio-device "Mixtrack Go"

# Stream live daemon logs
journalctl -u miniscratchd -f
```

---

## 7. Steam Deck Installation & Gaming Mode Guide

MiniScratch runs **natively as a Linux `x86_64` ELF binary** directly inside **SteamOS Gaming Mode** at full **`1280×800`** borderless touchscreen fullscreen with low-latency PipeWire/ALSA audio and **zero root / `steamos-readonly` modifications** (survives every SteamOS system update!).

### 7.1 Build or Download `MiniScratch-SteamDeck-x86_64.tar.gz`

Choose whichever method fits your setup:

1. **Build from macOS / Windows / Linux using Docker (Recommended):**
   ```bash
   ./scripts/build_steamdeck.sh --docker
   ```
   Produces `dist/MiniScratch-SteamDeck-x86_64.tar.gz` compiled against Ubuntu 22.04 (`glibc 2.35`) for broad SteamOS 3.5 / 3.6 / 3.7+ compatibility.
2. **Build directly on the Steam Deck inside Distrobox (zero `sudo` on host OS):**
   ```bash
   distrobox create -n miniscratch-build -i ubuntu:22.04
   distrobox enter miniscratch-build -- bash -c "
     sudo apt-get update && sudo apt-get install -y build-essential cmake ninja-build pkg-config \
       libasound2-dev libudev-dev libfreetype6-dev libfontconfig1-dev libgl1-mesa-dev \
       libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev
     ./scripts/build_steamdeck.sh
   "
   ```
3. **Download from GitHub Actions CI:** Grab the `MiniScratch-SteamDeck-x86_64` artifact from `.github/workflows/build.yml`.

### 7.2 Zero-Root Installation into SteamOS Gaming Mode

Copy `MiniScratch-SteamDeck-x86_64.tar.gz` to your Steam Deck (via USB stick, Warpinator, or `scp`), open **Konsole** in Desktop Mode (or SSH in), and run:

```bash
tar -xzf MiniScratch-SteamDeck-x86_64.tar.gz
cd MiniScratch-SteamDeck-x86_64
./install_steamdeck.sh
```

What `install_steamdeck.sh` does (100% under `~/.local/` — zero root needed):
- Installs `MiniScratch` ELF binary and `launch_steamdeck.sh` (which sets `MINISCRATCH_STEAMDECK=1` and `PIPEWIRE_LATENCY=128/48000`) into `~/.local/share/MiniScratch/`.
- Installs the Studio Standalone app icon (`hicolor` PNGs + SVG) and `~/.local/share/applications/miniscratch.desktop`.
- Automatically backs up Steam's `shortcuts.vdf` (`shortcuts.vdf.bak`), adds **MiniScratch** to Steam's Non-Steam library, and installs custom Gaming Mode capsule, hero, logo, and icon grid artwork.

### 7.3 Launching & Performing on Steam Deck

1. Switch back to **Gaming Mode** (or restart Steam) → **Library → Non-Steam → MiniScratch** → **Play**.
2. Plug your **Numark MixTrack Go** into the Steam Deck's USB-C port (or a powered USB-C PD hub to charge while scratching). MiniScratch auto-detects hot-plug within 0.5 s and exits Demo Lightshow.
3. Tap **`AUDIO`** in the top bar → select **`Numark MixTrack Go Audio`** → set **Main Out** = `Ch 1–2` and **Cue / PFL Out** = `Ch 3–4` → tap **`TEST MAIN`** and **`TEST CUE`**.
4. Copy any `.mscratch.json` Virtual Crate (plus its relative audio folder) into `~/.local/share/MiniScratch/` to browse and load it live from the MixTrack Go Browse wheel — MiniScratch remembers and reopens your last crate automatically!
5. Tap **`EXIT`** in the top-right corner at any time to cleanly close MiniScratch (turning hardware LEDs off) and return straight to the SteamOS Gaming Mode UI.

To cleanly uninstall the Steam shortcut later:
```bash
python3 ~/.local/share/MiniScratch/register_steam_shortcut.py --uninstall
```

---

## 8. Troubleshooting & Hardware Probe (`miniscratch_probe`)

### Phase 0 Hardware Probe CLI

Whenever troubleshooting MIDI bytes, USB HID, or audio devices on macOS, Linux, Raspberry Pi, or Steam Deck, run `miniscratch_probe`:

```bash
# List all Audio, MIDI, and USB HID devices without blocking
./build/miniscratch_probe_artefacts/Release/miniscratch_probe --dump-only

# Live-log raw MixTrack Go hex bytes + decoded MiniScratch ControlEvents (Ctrl+C to stop)
./build/miniscratch_probe_artefacts/Release/miniscratch_probe

# Export default hardware map JSON so you can customize any byte without recompiling
./build/miniscratch_probe_artefacts/Release/miniscratch_probe --export-json ~/Library/MiniScratch/mixtrack_go_map.json
```

### Common Issues & Quick Fixes

| Symptom | Cause & Fix |
|---|---|
| **Platters don't move in Ableton Live MIDI Mode (buttons/knobs work)** | Ableton VST3 deduplicates repeated identical CC 6 ticks and flattens MIDI channels. Launch **`MiniScratch MIDI Bridge.app`**, enable **Track** for **`MiniScratch Canonical MIDI`** (disable raw `Numark MixTrack Go`), and route your track's **MIDI From** to **`MiniScratch Canonical MIDI`** — or switch MiniScratch to **`MODE: HID / DIRECT`** for live audio jamming. |
| **Ableton still doesn't recognize updated MIDI Bridge controls** | Make sure you copied the latest `MiniScratch.vst3` / `MiniScratch.component` from `build/MiniScratch_artefacts/Release/` into `/Library/Audio/Plug-Ins/` and restarted Ableton Live. |
| **No sound in MixTrack Go headphones (Cue/PFL)** | Open **`AUDIO`** (Standalone), select **`Numark MixTrack Go Audio`**, click **`ENABLE ALL OUTPUT CHANNELS`**, assign **Cue / PFL Out** to `Ch 3–4`, and check that the **`CUE`** slider / physical `CUE LEVEL` knob is turned up. In DAWs, route Bus 1 (`Headphone PFL 3/4`) to hardware outputs `3–4`. |
| **MixTrack Go stays in rainbow Demo Attract Lightshow** | Wait ~2–3 seconds after plugging in while MiniScratch runs its post-demo LED resync sequence, or click **`MODE`** / reconnect USB. Confirm no other DJ app (Serato / djay) holds exclusive control. |
| **macOS says app/plugin is damaged or can't be verified (local builds)** | Ad-hoc sign the bundle locally: `codesign --force --deep --sign - /path/to/MiniScratch.app` (and remove quarantine if downloaded: `xattr -dr com.apple.quarantine /path/to/MiniScratch.app`). |
| **Linux / Raspberry Pi cannot open MixTrack Go USB/MIDI** | Ensure your user is in the `audio` group (`sudo usermod -aG audio $USER`, then log out/in) and `/etc/udev/rules.d/99-mixtrack-go.rules` is installed and reloaded (`sudo udevadm control --reload-rules && sudo udevadm trigger`). |
