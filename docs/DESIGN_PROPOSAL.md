# MiniScratch — Architecture & Product Design Proposal

**A Cross-Platform JUCE Portablism & DAW-Recordable Scratch Instrument for the Numark Mixtrack Go**

> **Version:** 0.1 (Design Proposal)  
> **Target Hardware:** Numark Mixtrack Go (Primary) + Extensible HID/MIDI Scratch Controllers  
> **Platforms & Formats:** macOS (Standalone, VST3, AU) · Windows (Standalone, VST3) · Raspberry Pi (Headless Linux Appliance) · iOS & iPadOS (Standalone + AUv3)  
> **Reference Inspirations:** Portablism Gear SC500 (Rasteri SC1000/SC500), NKYC Lab SHINOBI FADER M & SHINOBI DJ App  
> **Open-Source DSP & Controller Reference:** Mixxx (`github.com/mixxxdj/mixxx`)

---

## Table of Contents

1. [Executive Summary & Product Vision](#1-executive-summary--product-vision)
2. [Deep Research Synthesis](#2-deep-research-synthesis)
   - [2.1 Numark Mixtrack Go Hardware Teardown](#21-numark-mixtrack-go-hardware-teardown)
   - [2.2 Portablism Gear SC500 DNA](#22-portablism-gear-sc500-dna)
   - [2.3 NKYC Lab SHINOBI FADER M & SHINOBI DJ DNA](#23-nkyc-lab-shinobi-fader-m--shinobi-dj-dna)
3. [100% Mixtrack Go Feature Utilization & Portablism Control Map](#3-100-mixtrack-go-feature-utilization--portablism-control-map)
4. [Dual-Protocol Architecture: MIDI Mode vs. HID / Direct Mode](#4-dual-protocol-architecture-midi-mode-vs-hid--direct-mode)
   - [4.1 Perfect DAW Recording & Playback in Ableton Live (MIDI Mode)](#41-perfect-daw-recording--playback-in-ableton-live-midi-mode)
   - [4.2 Canonical Scratch-MIDI Protocol Specification](#42-canonical-scratch-midi-protocol-specification)
   - [4.3 HID / Direct-Hardware Mode (Standalone, Pi & Non-Recordable VST/AU)](#43-hid--direct-hardware-mode-standalone-pi--non-recordable-vstau)
5. [Core Real-Time Audio & Scratch DSP Engine](#5-core-real-time-audio--scratch-dsp-engine)
6. [Leveraging Mixxx (`mixxxdj/mixxx`) & Open-Source Licensing](#6-leveraging-mixxx-mixxxdjmixxx--open-source-licensing)
7. [Platform-Specific Architecture (Headful & Headless)](#7-platform-specific-architecture-headful--headless)
   - [7.1 macOS & Windows (Standalone, VST3, AU)](#71-macos--windows-standalone-vst3-au)
   - [7.2 Raspberry Pi Headless Portablism Appliance (`miniscratchd`)](#72-raspberry-pi-headless-portablism-appliance-miniscratchd)
   - [7.3 iOS & iPadOS (Docked Controller + Touch Scratch App / AUv3)](#73-ios--ipados-docked-controller--touch-scratch-app--auv3)
8. [UI / UX Design & Visual Modes](#8-ui--ux-design--visual-modes)
9. [CMake Project Structure & Real-Time Engineering Standards](#9-cmake-project-structure--real-time-engineering-standards)
10. [Phased Implementation Roadmap & Open Decisions](#10-phased-implementation-roadmap--open-decisions)

---

## 1. Executive Summary & Product Vision

**MiniScratch** transforms the ultra-portable **$99 Numark Mixtrack Go** into a dedicated, zero-compromise **portablism scratch instrument** and **studio-grade DAW scratch plugin**.

Traditional DJ suites (Serato DJ, djay, VirtualDJ) treat micro-controllers like the Mixtrack Go as toy party mixers: their crossfader curves are soft, scratch physics are hidden behind consumer defaults, there is no headless embedded mode for portable battery rigs, and **you cannot cleanly record a live turntable scratch routine as editable, perfectly repeatable MIDI inside a DAW like Ableton Live**.

Meanwhile, dedicated portablism instruments prove what turntablists actually want:
- The **Portablism Gear SC500** proves that a pocket-sized, headless, plug-and-play scratch instrument with razor-sharp cut-in lag, `±100%` ultra-pitch, 4 instant hot cues, USB flash-drive `beats/` + `samples/` folders, and 1-button recording unlocks effortless anywhere practice.
- The **NKYC Lab SHINOBI FADER M + SHINOBI DJ App** proves that modern portablists thrive on expressive digital tools: **Pitch Synth (Tone Play)**, **Transformer gates**, **Fader Start**, **Cut-Lag calibration**, **Flip/Hamster ergonomics**, **Training Mode with metronome & pattern visualizers**, and **mobile touch platters**.

**MiniScratch fuses all three worlds into a single C++20 / JUCE codebase:**

| Capability | MiniScratch Solution |
|---|---|
| **All-in-One Portablism** | Full SC500-style Scratch Deck + Beat/Looper Deck (or Dual Scratch Battle Mode), `±100%` ultra-pitch, software InnoFader-grade cut-in curve, hamster/dual-cut, cut-beat, and direct WAV recording. |
| **100% Hardware Coverage** | Exploits *every* Mixtrack Go feature—capacitive platters, **Acapella / Instrumental** stem buttons, **5 Pad Modes** (reimagined with Pitch Synth & Transformer FX), **Fade FX**, **Filter/Low EQ**, **Browse/Load**, **24-bit/48 kHz 4-ch audio**, and **Bluetooth LE MIDI**. |
| **Perfect Ableton / DAW Recording** | **MIDI Mode** introduces a collision-free, anchor-synced **Canonical Scratch-MIDI Protocol** (14-bit Pitch Bend + safe CCs + sample-accurate `processBlock` playback) that conquers Ableton Live's MIDI channel flattening and relative-jog sticker drift. |
| **Zero-Setup Live Jamming** | **HID / Direct-Hardware Mode** opens the controller on a dedicated 1 kHz background I/O thread via lock-free SPSC queues for Standalone apps, Raspberry Pi headless rigs, and drop-in non-recordable VST3/AU scratching. |
| **Headless & Headful** | Runs with a 60fps GPU-accelerated Battle UI on macOS/Windows/iOS/iPadOS **and** compiles cleanly with zero X11/GUI dependencies as a sub-6-second booting headless **Raspberry Pi appliance** with USB-stick hot-plug, hardware LED feedback, audio cues, and an optional mobile Web UI. |
| **Battle-Tested DSP Lineage** | Directly leverages proven DSP, alpha-beta vinyl physics, `hidapi` controller I/O, Stems mixing, and Numark protocol patterns from **Mixxx** (`mixxxdj/mixxx`). |

---

## 2. Deep Research Synthesis

### 2.1 Numark Mixtrack Go Hardware Teardown

The **Numark Mixtrack Go** (successor to the DJ2Go2 Touch) packs an unusually rich control surface and audio subsystem into an ultra-compact `$99` chassis:

| Specification | Details |
|---|---|
| **Dimensions & Weight** | `324 × 93 × 40 mm` (`12.76" × 3.66" × 1.56"`), `0.6 kg` (`1.32 lbs`) — fits on an airplane tray or next to a Raspberry Pi + power bank. |
| **Deck Ergonomics** | 2 **non-mirrored (identical)** decks to preserve muscle memory between left and right platters. |
| **Jog Wheels** | Dual **capacitive-touch** micro-platters: conductive top plate (touch-to-scratch / hold / stop) + outer rim (pitch bend / nudge). |
| **Audio Interface** | Built-in **24-bit / 48 kHz** USB class-compliant 4-channel soundcard: **Main Out** (`1/8"` / `3.5 mm` TRS, Ch 1–2) + **Headphone Out** (`1/8"` / `3.5 mm` TRS, Ch 3–4 PFL). |
| **Connectivity & Power** | **USB-C** (data + bus power, minimum `5V / 500 mA`) + **Bluetooth Low Energy (BLE 4.2+) MIDI**. No internal battery; runs wirelessly off any USB power bank via USB-C. *(Note: when operating over BLE-MIDI, the internal USB audio interface is inactive and audio routes through the host device.)* |
| **Control Surface Inventory** | **Per Deck (×2):** Capacitive Jog Wheel, Compact Tempo/Pitch Fader, 4 Multi-Function Performance Pads, `Pad Mode` button (5 modes), `Acapella` button, `Instrumental` button, `Play/Pause`, `Cue`, `Sync`, `Shift/Mode`, `Filter / Low EQ` knob, `Channel Level` knob, `Headphone PFL Cue` button.<br>**Center Mixer:** Push-encoder `Browse` knob, `Load 1` / `Load 2` buttons, `Main Level` knob, `Cue Level` knob, `Fade FX` button, `Crossfader`, `Bluetooth Status LED`. |
| **Protocol Profile** | USB Class-Compliant MIDI + Audio (zero drivers on macOS, Windows, Linux/ALSA, iOS/iPadOS) + BLE-MIDI (auto-enters pairing mode when powered from a power bank; paired in-app via CoreMIDI/BLE central rather than OS settings). Uses Numark/inMusic Serato-compatible MIDI & SysEx conventions (including state-dump SysEx `F0 00 20 7F 03 01 F7` for physical control sync on startup). |
| **Bundled Ecosystem Clues** | Ships with a compact **smartphone stand** and `3.5 mm`-to-RCA breakout cable — validating a docked iPhone/iPad telemetry display sitting directly above the controller! |

**Critical Portablism Observations & Hardware Compromises We Compensate For in Software:**
1. **Short Pitch Sliders & Small Jog Wheels:** Micro-platters have coarser mechanical angular travel than a 7" vinyl platter, and short sliders can feel jumpy at `±100%` ultra-pitch. **Software mitigation:** Tunable platter sensitivity/RPM scaling (`33⅓ / 45 / Custom`), alpha-beta slipmat smoothing, configurable anti-jitter deadband, and software pitch-smoothing / Pad Pitch-Synth for exact musical intervals.
2. **Standard Budget Crossfader:** The stock crossfader is a smooth DJ pot rather than a magnetic Mini InnoFader Pro. **Software mitigation:** Ultra-steep programmable **digital Cut-In Calibration** (user calibrates exact L/R mechanical endpoints once, and MiniScratch maps the first `0.5%–5%` of travel to an instantaneous `0 dB` click-free `1.5 ms` cosine ramp), plus **Dual-Side Cut** so scratchers can cut on either end to distribute wear!
3. **No 3-Band EQ:** Replaced by a single bipolar `Filter / Low EQ` knob + dedicated `Acapella`/`Instrumental` Stems controls — which actually suits portablism *better* (carving sub-bass off a scratch sample or stripping vocals from a beat takes one motion).

---

### 2.2 Portablism Gear SC500 DNA

Conceptualized by Andy "Rasteri" Tait (open-source `rasteri/SC1000`, running customized `xwax` on embedded Linux) and manufactured by ScratchLife GmbH:

- **Instant Headless Appliance Workflow:** Plug in `5V` USB power + headphones/speaker + USB flash drive with `/beats/` and `/samples/` folders → cutting in seconds with zero laptop or monitor.
- **Dedicated Scratch Deck + Beat Deck Paradigm:** One deck dedicated to looping backing beats, one dedicated to scratching vocal/phrase samples, with independent volume balance.
- **Portablist-First Fader Settings (`scsettings.txt`):**
  - Programmable **Fader Cut-In** (open/close calibration thresholds)
  - **Dual-Sided Cut** (cuts cleanly on both sides for regular & goofy-foot styles)
  - **Cut-Beat Mode** (mutes/cuts the backing beat when slammed to the extreme opposite side)
  - **Hamster / Reverse** toggle
- **Platter & Transport Nuances:** `±100%` ultra-pitch, **Jog Reverse**, **4 Hot Cues**, **Sample Brake Speed**, **Slipmat Friction/Inertia**, **Sticker Drift Correction** (eliminates cue drift when platter rests), **Shift + Random Sample**, and **Shift + Record** straight to USB storage.

---

### 2.3 NKYC Lab SHINOBI FADER M & SHINOBI DJ DNA

An ultra-compact (`24 × 54 × 30 mm`, `50 g`) USB bus-powered 20 mm dual-rail crossfader paired with the iOS/Android SHINOBI DJ app:

- **Pitch Synth (Tone Play) Mode:** Transforms pitch control into discrete musical semitone steps so turntablists can play melodies on a sustained tone/sample while scratching.
- **Transformer Button(s):** Momentary/latched rhythmic audio kill-gates independent of the crossfader for rapid stutter/transformer cuts.
- **Fader Start:** Automatically triggers sample playback from the active cue point the instant the crossfader opens.
- **Cut-Lag Calibration UI:** Interactive calibration wizard measuring physical fader endpoints and letting the user dial exact cut-lag distance in millimeters/percentage.
- **Flip Mode:** Instant orientation flip (Deck A↔B, regular↔hamster, left↔right UI ergonomics).
- **Training Mode:** Built-in **BPM Metronome** + real-time **Scratch Pattern Visualizer** (visual fader-gate + platter-direction tracks for learning Baby, Chirp, Tear, Flare, Crab, Orbit) + live fader/platter telemetry overlay.
- **Looper & Sampler Ecosystem:** Tightly integrated portablism looper deck + touch platter / virtual fader for mobile-only practice.

---

## 3. 100% Mixtrack Go Feature Utilization & Portablism Control Map

MiniScratch introduces **two selectable Deck Topologies** (switchable in-app or via `Shift + Browse Press` in headless mode):
- **Topology A — Portablism Split Mode (Default, SC500-Style):** **Deck 1 = Scratch Deck** (skipless scratch sentences, 4 Hot Cues, Pitch Synth, Ultra-Pitch, Pad FX) | **Deck 2 = Beat / Looper Deck** (looper beats, BPM sync to DAW or free-run, Auto-Loop, Instant Stems Beat-Stripping). *(Flip Mode swaps Deck 1 ↔ Deck 2 instantly for left-handed / goofy-foot scratchers!)*
- **Topology B — Dual Battle / Juggle Mode:** Both Deck 1 and Deck 2 are full scratch decks (beat juggling, dual-vocal scratching, instant doubles, cross-deck stem mashups).

### Complete Control Surface Mapping Table

| Hardware Control | Primary Function (Normal) | Shift Layer (`Hold Shift + Control`) | LED / Feedback Behavior |
|---|---|---|---|
| **Jog Wheel (Top Capacitive)** | Instant vinyl grab & scratch (alpha-beta slipmat physics; spinback inertia on release) | Fast needle-drop / scrub across long skipless tracks | Ring pulse on UI / audio chirp at cue pass |
| **Jog Wheel (Outer Rim)** | Pitch bend / micro-nudge (Beat Deck) or fine sticker-position trim (Scratch Deck) | Adjust active FX parameter (Echo feedback / Filter resonance) | — |
| **Crossfader** | Ultra-sharp Battle Cut (calibrated cut-in lag, hamster/dual-cut/cut-beat aware) | Temporary smooth blend override *(or adjust Cut-In calibration in Calib Mode)* | Real-time cut-gate LED / UI trace |
| **Fade FX Button** | Arm/Disarm crossfader-driven transition FX (Echo-Out, Brake, HPF Sweep, Gate Roll) | Cycle active Fade FX algorithm (4 presets; LED blink count = preset #) | Solid = Armed; Flash = FX active during sweep |
| **Browse Knob (Turn)** | Scroll `samples/` (Deck 1 focus) or `beats/` (Deck 2 focus) | Scroll Training BPM / Cycle Crossfader Curve / Navigate Settings | Audio preview / OLED/UI highlight |
| **Browse Knob (Push)** | Toggle folder ↔ track list *(Hold 1s: toggle Split ↔ Dual-Battle Topology)* | Toggle **Flip Mode** (Deck 1↔2 & Hamster ergonomics) | Double-chirp confirm in headphones |
| **Load 1 / Load 2** | Load selected sample/beat to Deck 1 / Deck 2 *(Double-press: Instant Doubles)* | **Shift + Load 1:** Toggle Filter ↔ Low EQ mode<br>**Shift + Load 2:** **Random Scratch Sample** (SC500!) | Flash on load complete |
| **Filter / Low EQ Knob (×2)** | Bipolar LPF/HPF Color Filter (zero-detent bypass at 12 o'clock) | Alternate: Low-Shelf Bass Cut EQ (carve sub-bass out of vocal cuts) | — |
| **Channel Level Knob (×2)** | Independent Scratch Sample volume & Beat/Looper volume | Input Trim / Auto-Gain target | — |
| **Main Level & Cue Level** | Master Output (`3.5mm` Ch 1–2) & Headphone PFL (`3.5mm` Ch 3–4) gain | Cue Mix (PFL ↔ Master blend in headphones) | — |
| **Headphone PFL Cue (1 / 2)** | Route Deck 1 / Deck 2 pre-fader to headphones | **Shift + PFL 1:** Toggle **Headphone Metronome** (Training Click, PFL-only!)<br>**Shift + PFL 2:** Toggle **Cut-Beat** mode | Lit when routed to headphones |
| **Tempo / Pitch Fader (×2)** | Deck playback speed (`±8%`, `±16%`, `±50%`, **`±100%` Ultra-Pitch**) | Fine-tune pitch offset / Sticker-Drift Zero trim | — |
| **Play / Pause (×2)** | Motor Start/Stop (configurable vinyl start-up & brake torque curve) | Instant Stutter Play from active Cue point | Lit = Motor On; Slow blink = Braking |
| **Cue (×2)** | Standard Cue set/preview (hold to preview, release returns to cue) | **Shift + Cue 1:** Return to track start / Reset Anchor<br>**Shift + Cue 2:** **Start / Stop Direct WAV Recording!** | Deck 2 Cue pulses red/bright while recording |
| **Sync (×2)** | Lock Deck BPM to Opposite Deck — or to **DAW Host Tempo** (in VST3/AU mode!) | Cycle Pitch Range (`±8% → ±16% → ±50% → ±100%`) *(Hold 1s: Toggle Keylock)* | Lit = Synced; Fast blink = `±100%` Ultra-Pitch |
| **Acapella Button (×2)** | Instant Vocal Isolation (`.stem.mp4` / 4-WAV stems, or Mid-Side Vocal Focus EQ fallback) | Toggle **Hamster / Crossfader Reverse** | Lit = Acapella Active |
| **Instrumental Button (×2)** | Instant Instrumental Isolation (mutes vocal stem for clean beat backing) | Toggle **Jog Wheel Reverse** (SC500!) | Lit = Instrumental Active |
| **Pad Mode Button (×2)** | Cycles 5 Pad Banks: `1. Hot Cues` → `2. Loops GO` → `3. Pad FX GO` → `4. Pitch Synth` → `5. Stems` | Quick-toggle **Fader Start** ON/OFF | Mode indicator LEDs + Headphone tone ID |
| **4 Performance Pads (×2)** | **Bank 1 (Hot Cues):** Jump/Set Cues 1–4<br>**Bank 2 (Loops GO):** `1/4`, `1/2`, `1`, `4` Beat Auto-Loops (or Beat-Jump)<br>**Bank 3 (Pad FX GO):** `P1` Transformer Gate, `P2` Dub Echo `1/2`, `P3` Vinyl Brake, `P4` Slip-Reverse<br>**Bank 4 (Pitch Synth):** Musical Tone-Play steps (`Root`, `+3st`, `+5st`, `+7st` / custom scale)<br>**Bank 5 (Stems):** Mute/Solo `Vocals`, `Drums`, `Bass`, `Melody` | **Bank 1:** Delete Hot Cue 1–4<br>**Bank 2:** Shift Loop Size Bank (Small / Normal / Large)<br>**Bank 3:** `P1` 1/2 Loop Roll, `P2` Echo-Out, `P3` Brake-Start, `P4` Lo-Fi Vinyl Crackle<br>**Bank 4:** Shift Pitch Synth Octave / Scale Preset<br>**Bank 5:** Solo Stem (instead of Mute) | Bank-coded brightness / pulse + VU fallback |
| **Bluetooth LED & USB-C** | Wired USB-C = Audio + MIDI/HID + Power; Power Bank = BLE-MIDI Wireless Mode | Hold `Shift + Fade FX + Sync` (3s) on boot = Enter **Fader Cut-In Calibration Wizard** | Solid = Connected; Flash = BLE Pairing |

---

## 4. Dual-Protocol Architecture: MIDI Mode vs. HID / Direct Mode

MiniScratch explicitly separates **Controller Transport** from the **DSP Engine** via a clean lock-free `ControlEvent` bus. Users switch seamlessly between **MIDI Mode** and **HID / Direct Mode** depending on workflow:

```mermaid
flowchart LR
    subgraph HW["Numark Mixtrack Go"]
        USB["USB-C (MIDI / Audio / HID)"]
        BLE["Bluetooth LE MIDI"]
    end

    subgraph M_MODE["MODE 1: MIDI MODE (DAW-Recordable)"]
        BRIDGE["Optional MiniScratch MIDI Bridge / AU-MIDI-FX\n(Packs Multi-Ch -> Ch-1 Canonical Scratch-MIDI)"]
        DAW["DAW Track (Ableton / Logic / FL / Reaper)\nRecords Standard MIDI Clip"]
        PROC_M["MiniScratch VST3 / AU\nprocessBlock(MidiBuffer) Sample-Accurate"]
    end

    subgraph H_MODE["MODE 2: HID / DIRECT-HARDWARE MODE"]
        HID["HardwareIoThread (1 kHz Poll)\nhidapi (Mixxx) + Direct OS RawMIDI"]
        SPSC["Lock-Free SPSC Ring Buffer\n(Timestamped ControlEvents)"]
        PROC_H["MiniScratch Engine\n(Standalone / Raspi / Non-Recordable VST3/AU)"]
    end

    LED["Bidirectional LED Feedback Output"]

    USB --> BRIDGE --> DAW --> PROC_M
    BLE --> DAW
    USB --> HID --> SPSC --> PROC_H
    PROC_M -.-> LED
    PROC_H -.-> LED
```

### 4.1 Perfect DAW Recording & Playback in Ableton Live (MIDI Mode)

Recording live DJ controller scratching into a DAW and achieving **bit-accurate, seek-safe playback** is notoriously tricky. Standard DJ software cannot do it, and naive MIDI recording breaks inside Ableton Live for **three specific technical reasons**. MiniScratch solves all three by design:

#### Challenge 1: Ableton Live Flattens Multi-Channel MIDI to Channel 1
- **The Problem:** Numark controllers emit Deck 1, Deck 2, Mixer, and Performance Pads across multiple MIDI channels (e.g., Ch 1, Ch 2, Ch 5, Ch 6). When you arm a standard MIDI Track in Ableton Live with `MIDI From: Numark Mixtrack Go (All Channels)`, **Ableton merges all incoming messages onto Channel 1**, causing Deck 1 and Deck 2 controls (which share identical note/CC numbers on different channels!) to collide.
- **The MiniScratch Solution (3 Supported Workflows):**
  1. **Single-Track Canonical Mode (Recommended for Ableton Live):** A tiny zero-latency helper (available as an **AU MIDI FX / Virtual MIDI Port / Standalone Bridge** — *"MiniScratch MIDI Router"*) translates the Mixtrack Go's raw multi-channel MIDI into **MiniScratch Canonical Scratch-MIDI on Channel 1**, where every Deck 1, Deck 2, and Mixer control occupies a unique, non-overlapping CC/Note/PitchBend address! Ableton records *everything* onto a **single MIDI clip** with zero collisions and zero setup friction.
  2. **MPE Preservation Mode (Ableton Live 11/12 Native, Zero Bridge!):** MiniScratch overrides `supportsMPE() const override { return true; }`. When the user enables *MPE Mode* on the plugin wrapper in Live, per-channel MIDI note/expression streams are preserved cleanly on a single track.
  3. **Native Multi-Track / Multi-Channel Mode:** Works natively without any bridge in DAWs that preserve multi-channel clips (Logic Pro, Reaper, Bitwig, Cubase, Studio One), or in Ableton using two MIDI tracks (`Ch 1 → Deck 1`, `Ch 2 → Deck 2`) routed into MiniScratch.

#### Challenge 2: Relative Jog Wheel Drift & Mid-Clip Seeking ("Sticker Drift")
- **The Problem:** Jog wheels output *relative* ticks (`+1` / `-1`). If a DAW clip records only relative ticks:
  - Starting playback at **Bar 5** instead of Bar 1 means the plugin missed the ticks from Bars 1–4, so the vinyl needle is at the wrong place in the sample!
  - Looping **Bars 2–4** causes cumulative drift on every loop cycle.
- **The MiniScratch Solution — Hybrid "Anchor + High-Res Motion" Recording:**
  - Every **Hot Cue trigger**, **Cue press**, **Play start**, and **Jog Touch-Down** emits a **deterministic Position Anchor** (either Cue ID + exact fractional offset via Pitch Bend / Dual-CC, or an Anchor Sync Marker).
  - Between anchors, jog rotation is recorded using **14-bit Pitch Bend (`0–16383`)** carrying continuous **anchored platter phase delta** (wrapped cleanly across a 1-revolution or 4-bar high-resolution window) plus a **Touch Gate (`CC 64`)**.
  - On DAW playback, whenever the host jumps/loops (`AudioPlayHead::PositionInfo` detects a transport discontinuity), MiniScratch reads the clip's chased MIDI state (CCs + Pitch Bend + last Anchor Note) and snaps the virtual needle to the **exact sub-sample groove position**!
  - **Optional Dual-Capture Host Automation Mirror:** MiniScratch also exposes `Deck1_Pos`, `Deck1_Vel`, `Deck1_Touch`, `Crossfader`, `Filter`, and `Stems` as `juce::AudioProcessorValueTreeState` parameters, allowing DAW users to optionally record or hand-draw **Ableton Clip Envelopes / Automation Lanes** directly!

#### Challenge 3: Ableton Live VST3 Undefined-CC Dropping & Block-Jitter
- **The Problem:** Ableton Live's VST3 host layer is known to ignore or drop "undefined" MIDI CC numbers in certain routing configurations, and block-level crossfader processing smears fast crab/twiddle cuts when buffer sizes are ≥ 256 samples.
- **The MiniScratch Solution:**
  - The Canonical Scratch-MIDI protocol strictly uses **universally preserved standard MIDI messages**: 14-bit Pitch Bend, Standard Defined CCs (`CC 1, 2, 4, 7, 10, 11, 12, 13, 64–69, 70–79`), and standard MIDI Notes (`0–127`).
  - Inside `processBlock(AudioBuffer<float>&, MidiBuffer&)`, MiniScratch walks `MidiBuffer` events at their exact **`samplePosition`**, splitting the audio buffer into sub-block segments around every crossfader cut, cue jump, or jog tick. Result: **Sample-accurate, buffer-size-independent playback** — a 64-sample live take bounces identically at 1024-sample offline Freeze/Flatten!

---

### 4.2 Canonical Scratch-MIDI Protocol Specification

Designed for **Channel 1 Single-Track Compatibility** (Ableton Live safe) with full 14-bit precision where it matters:

| Signal | MIDI Message (Ch 1) | Resolution / Encoding | Why This Assignment |
|---|---|---|---|
| **Deck 1 Platter Position / Motion** | **Pitch Bend** (`0xE0`) | **14-bit (`0–16383`)** | Native 14-bit in every DAW; never thinned or dropped by Ableton VST3. Encodes continuous anchored phase (16,384 steps/rev = `0.022°` resolution!). |
| **Deck 1 Capacitive Touch Gate** | **CC 64** (Sustain) | `≥ 64` Held, `< 64` Released | Chased automatically by all DAWs on seek/loop! |
| **Crossfader Position** | **CC 1** (Mod MSB) + **CC 33** (LSB) | **14-bit (`0–16383`)** (graceful 7-bit fallback) | Universally recorded, editable as a crisp Mod Wheel lane in Ableton Clip View. |
| **Deck 2 Platter Motion** | **CC 2** (Breath MSB) + **CC 34** (LSB) | **14-bit** (relative or anchored) | Enables simultaneous 2-deck juggling on a single MIDI track. |
| **Deck 2 Capacitive Touch Gate** | **CC 66** (Sostenuto) | `≥ 64` Held, `< 64` Released | Chased cleanly by DAWs without colliding with Deck 1 Touch (`CC 64`). |
| **Deck 1 / Deck 2 Pitch Fader** | **CC 4** (Foot) / **CC 12** (FX1) | 7-bit or 14-bit (`+CC 36/44`) | Supports smooth `±100%` ultra-pitch curves. |
| **Deck 1 / Deck 2 Filter / Low EQ** | **CC 74** (Cutoff) / **CC 71** (Reso) | 7-bit centered (`64` = bypass) | Standard Synth/MPE-friendly filter CCs. |
| **Deck 1 / Deck 2 Channel Level** | **CC 7** (Vol) / **CC 11** (Expr) | 7-bit (`0–127`) | Standard mixer gain lanes. |
| **Fade FX Depth / Active** | **CC 13** (FX2) / **CC 68** (Legato) | Continuous + Gate | Records Fade FX sweeps cleanly. |
| **Anchor Sync / Sample Bank Select** | **CC 0** (Bank MSB) + **Program Change** | Sample Slot `0–127` per Bank | Recalls exact scratch sample & beat file on clip playback! |
| **Deck 1 Hot Cues 1–4** | **Notes `C2–D#2` (`36–39`)** | Note-On triggers instant cue | Visible as drum-hit blocks in Ableton's piano roll — easy to quantize or nudge! |
| **Deck 1 Pitch Synth (Tone Play)** | **Notes `C3–B4` (`48–71`)** | Chromatic semitone offset | Playable both from Mixtrack Go pads AND any MIDI keyboard / piano roll! |
| **Deck 1 Pad FX / Transformer Gates** | **Notes `C1–G1` (`24–31`)** | Note duration = gate duration! | Drawing a 1/16 note on `C1` literally draws a razor-clean **Transformer Scratch** in the piano roll! |
| **Deck 1 & 2 Stems (Voc/Drm/Bas/Mel)** | **Notes `C5–G5` (`72–79`)** + **CC 75–78** | Toggle/Momentary + Stem Gain | Fully records live **Acapella** & **Instrumental** drops! |
| **Deck 1 & 2 Transport (Play/Cue/Sync)** | **Notes `A1–B1` (`33–35`)** / **`A2–B2` (`45–47`)** | Note-On trigger | Deterministic motor start/brake and cue reset. |
| **Hardware Sync Handshake (Out)** | **SysEx `F0 00 20 7F 03 01 F7`** | Sent directly to Mixtrack Go out | Reads physical knob/fader positions on startup + drives live LED feedback. |

> **Creative Bonus for Producers:** Because **Transformer Gate (`C1`)**, **Hot Cues (`C2–D#2`)**, **Pitch Synth (`C3–B4`)**, and **Platter Phase (Pitch Bend)** live in a standard Ableton MIDI clip, you can **perform a scratch take live on the Mixtrack Go, then open Ableton's Piano Roll to tighten a mistimed crab click, quantize a hot-cue drop, or automate a Pitch Synth harmony — and re-render with 100% vinyl authenticity!**

---

### 4.3 HID / Direct-Hardware Mode (Standalone, Pi & Non-Recordable VST/AU)

When the user wants **zero-setup live performance** (Standalone app, Headless Raspberry Pi, or dropping MiniScratch onto a DAW track purely as a live scratch instrument without arming MIDI routing):

1. **Dedicated `HardwareIoThread` (Adapted from Mixxx `src/controllers/hid/`):**
   - Runs outside the audio and UI threads with elevated thread priority.
   - **Pluggable Hardware Backends:**
     - **`HidApiBackend`** (`hidapi`: IOKit on macOS, Win32 HID on Windows, `hidraw` on Linux/Raspi): Polls raw USB HID interrupt reports at up to **1000 Hz (1 ms)** for HID-native controllers, vendor HID interfaces (if exposed on Mixtrack Go firmware — verified in Phase 0 USB descriptor probe), and DIY/portablism HID faders (e.g., Shinobi Fader M, RP2040/Teensy InnoFader).
     - **`DirectRawMidiBackend`** (ALSA RawMIDI on Linux/Pi, CoreMIDI direct port on macOS/iOS, WinRT MIDI on Windows): Opens the Numark Mixtrack Go's class-compliant USB-MIDI port directly inside the app/plugin, completely bypassing the DAW's MIDI track routing!
     - **`BleMidiBackend`** (CoreMIDI BLE on iOS/macOS, WinRT BLE-MIDI on Windows, BlueZ MIDI on Linux): Wireless power-bank operation.
2. **Real-Time Safe Handoff:**
   - Each hardware packet is parsed into a 16-byte POD `ControlEvent { uint64_t timestampNs; ControlId id; int32_t value; uint8_t flags; }`.
   - Pushed into a lock-free SPSC ring buffer (`juce::AbstractFifo` / atomic head-tail queue).
   - Inside `processBlock()`, timestamps are mapped to exact sample offsets within the current audio block (`offset = clamp((eventNs - blockStartNs) * sampleRate / 1e9, 0, numSamples - 1)`), eliminating USB-to-audio block jitter!
3. **Full Bidirectional LED Feedback:**
   - A 30 Hz UI/Controller feedback timer diffs hardware LED state (only sending changed bytes to conserve USB/BLE bandwidth) so pad modes, active hot cues, recording status, Acapella/Instrumental, and Fade FX LEDs remain rock-solid.

---

## 5. Core Real-Time Audio & Scratch DSP Engine

All audio processing adheres strictly to **zero-allocation, lock-free real-time safety** inside `processBlock()` (no `new`/`malloc`, no `std::mutex`, no disk I/O, no `std::vector` resizing):

### 5.1 Vinyl Physics & Slipmat Emulation (`VinylPhysicsEngine`)
Adapted from **Mixxx's alpha-beta tracking filter** (`scratchEnable` / `scratchTick` / `scratchDisable`) and enhanced with SC500-style portablism physics:
- **Capacitive Touch Engaged:**
  - Incoming angular displacement ticks $\Delta \theta_k$ (scaled by `intervalsPerRev` and target platter RPM `33⅓`, `45`, or `Custom`) feed an **alpha-beta position-velocity observer**:
    $$\hat{x}_k = \hat{x}_{k-1} + \hat{v}_{k-1}\Delta t + \alpha (x_k - \hat{x}_{k-1})$$
    $$\hat{v}_k = \hat{v}_{k-1} + \frac{\beta}{\Delta t}(x_k - \hat{x}_{k-1})$$
  - Default battle-tuned coefficients: $\alpha = 0.125 \text{–} 0.25$ (snappier for micro-platters!), $\beta = \alpha / 32$, exposed as a single user-friendly **"Slipmat Tightness"** macro (`Tight Direct-Drive` ↔ `Butter Rug Slipmat`).
  - **Sticker Drift Correction (SC500 feature):** When the platter is held stationary (`|v| < epsilon` for > 15 ms), velocity clamps cleanly to `0.0` so the sample never creeps off the sticker cue point.
- **Capacitive Touch Released:**
  - Motor torque curve accelerates/decelerates smoothly from current hand velocity $\hat{v}$ back to target motor velocity $v_{\text{target}} = \text{baseRate} \times (1 + \text{pitchOffset}) \times \text{pitchSynthRatio}$, preserving natural **spinbacks** and **baby-drop releases**!
- **Motor Stop / Vinyl Brake:** Exponential/S-curve velocity decay (`50 ms` snappy stop to `3.0 s` slow power-down brake).

### 5.2 Sub-Sample Audio Resampler (`ScratchResampler`)
Why not basic linear interpolation (Mixxx's legacy `EngineBufferScaleLinear`)?
- During fast crab/chirp scratches and `±100%` ultra-pitch shifts, linear interpolation introduces audible high-frequency roll-off and metallic aliasing.
- **MiniScratch Resampler Architecture:**
  - **Active Scratch / Variable-Rate Path:** **4-point, 3rd-order Cubic Hermite (Catmull-Rom) Interpolation** with optional 2× oversampled anti-aliasing LPF when playback speed $|v| > 1.5\times$. Delivers warm, analog-like scratch transients with **zero lookahead latency** and negligible CPU cost (even on a Raspberry Pi Zero 2 W!).
  - **Optional Keylock / Master Tempo Path (Beat Deck or Key-Locked Vocals):** When keylock is enabled *and* deck is playing near steady rate without active touch scratching, smoothly crossfades (`10 ms`) into **Signalsmith Stretch** (MIT) or **Bungee** (MPL-2.0) — and instantaneously crossfades back to the zero-latency Cubic Hermite scratch path the millisecond the user's fingers touch the capacitive platter!

### 5.3 Sub-Sample Battle Crossfader (`BattleCrossfader`)
Improves upon Mixxx's block-level `EngineXfader::getXfadeGains` by running **per-sample** inside `processBlock()`:
- **Endpoint Calibration (`calMin`, `calMax`):** Maps the physical pot's actual mechanical deadzones (`e.g. 0.02..0.98`) to clean `0.0..1.0`.
- **Programmable Cut-In Lag (`cutIn = 0.005 .. 0.15`):** Audio opens from `-∞ dB` to `0 dB` across a selectable `0.5%–15%` travel window with a **`1.0–2.5 ms` raised-cosine de-click envelope** (zero pops/clicks even on instantaneous hard cuts!).
- **Portablist Modes:**
  - **Regular / Hamster (Reverse)**
  - **Dual-Side Cut (SC500-Style):** Cuts the scratch deck on *both* far-left and far-right edges (`center = open`), allowing both regular and goofy-foot hand cutting without flipping a switch!
  - **Cut-Beat Mode (SC500-Style):** Optional toggle where slamming the fader to the opposite edge cuts the Beat/Looper deck for dramatic beat-drop breaks.
  - **Fader Start (Shinobi-Style):** Crossing the cut-in threshold from closed → open automatically re-triggers the Scratch Deck from its active Hot Cue / Cue point.

### 5.4 Real-Time 4-Stem Mixer & Vocal Fallback (`StemMixer`)
Maximizes the Mixtrack Go's headline **Acapella**, **Instrumental**, and **Stems Pad Mode** controls:
- **Tier 1 — Native Multi-Stem Audio:** Decodes **NI `.stem.mp4`** (5 stereo streams: Master + Drums, Bass, Other, Vocals — matching Mixxx 2.6!) AND simple **4-WAV Stem Folders** (`track.stems/{vocals,drums,bass,other}.wav`) pre-loaded into lock-free memory buffers.
- **Tier 2 — Zero-Latency Fallback for Plain Stereo WAV/MP3:** Pressing `Acapella` or `Instrumental` on a normal stereo track engages a tuned **Mid-Side + Phase-Aligned Bandpass Isolator** (Vocals = Center `250 Hz–6 kHz`; Instrumental = Side + Sub-Bass `<200 Hz` + Air), ensuring the hardware buttons ALWAYS produce immediate, musical results!
- **Tier 3 — Optional Desktop Offline Stem Splitter:** On macOS/Windows, users can right-click any track → *"Pre-Split Stems"* (running a local Demucs/ONNX worker offline) to cache true 4-stem packs for both Desktop and USB export to the Raspberry Pi!

### 5.5 Battle FX Rack, Pitch Synth & Lock-Free Sample Engine
- **Filter / Low EQ (`BiquadFilter`):** Zero-delay-feedback (ZDF) State-Variable Filter (smooth resonance, LPF < 0.5, bypass @ 0.5, HPF > 0.5) or Linkwitz-Riley Low-Shelf kill (`Shift + Load 1`).
- **Fade FX & Pad FX GO:** Tempo-synced Dub Echo (with feedback filter), Transformer Gate (manual momentary OR BPM-synced 1/8, 1/16, 1/32 chopper), Vinyl Brake, Phaser, Flanger, Slip-Reverse, Lo-Fi Vinyl Crackle.
- **Pitch Synth (`PitchSynthEngine`):** Instantaneous rate multiplier $2^{\Delta s / 12}$ triggered by Pads 1–4 (configurable scales: Chromatic, Minor Pentatonic, Dorian, User 4-Note Chord) or incoming DAW MIDI notes `C3–B4` — zero latency, glides or snaps cleanly while scratching!
- **Lock-Free Sample Cache & Background WAV Recorder:**
  - Short scratch samples (`< 30 s`, typical skipless 12" scratch tools) decode completely into pre-allocated RAM buffers on a background loader thread and atomically swap pointers (`std::atomic<SampleBuffer*>`) with a `5 ms` crossfade — **zero disk glitching ever**, even during wild reverse-scratching!
  - Long backing tracks/beats use a lock-free ring-buffer streaming reader (inspired by Mixxx's `CachingReader`).
  - **Session Recorder:** Streams mixed stereo 24-bit/48 kHz PCM from the audio thread via a lock-free FIFO to a background `juce::AudioFormatWriter::ThreadedWriter` saving directly to WAV (USB stick on Pi, Documents/Recordings on Desktop/iOS).

---

## 6. Leveraging Mixxx (`mixxxdj/mixxx`) & Open-Source Licensing

You highlighted leveraging `https://github.com/mixxxdj/mixxx` and confirmed that **iOS/iPadOS will be built locally and deployed to personal devices via Xcode (no official App Store distribution)**. That decision unlocks **full, frictionless reuse of Mixxx's battle-tested C++ codebase across all 5 platforms**!

### Engineering Approach: Direct Mixxx Reuse (Qt-Decoupled) under GPLv3
1. **Unified Open-Source Licensing (`GPL-3.0-or-later`):**
   - Because there is no Apple App Store DRM conflict, transitioning the repository's `LICENSE` from `MIT` → **`GPL-3.0-or-later`** (preserving Mixxx copyright & attribution headers) cleanly unifies **Mixxx (`GPLv2+`)**, **open-source JUCE (`AGPLv3`/`GPLv3`)**, **`hidapi` (`BSD`)**, **`RubberBand` (`GPLv2+`) / `Bungee` (`MPL-2.0`)**, and **`FFmpeg` (`GPL`/`LGPL`)** across macOS, Windows, Raspberry Pi, and Xcode-deployed iOS/iPadOS!
2. **Surgical Qt Decoupling:**
   - Mixxx's `src/engine/` and `src/controllers/` use Qt primitives (`QObject`, `QString`, `QThread`, `ControlObject`). Rather than pulling Qt into a JUCE plugin/iOS/headless-Pi binary, we **extract and refactor the target Mixxx C++ modules directly**, replacing Qt types with zero-overhead C++20/JUCE equivalents (`std::atomic`, `juce::AbstractFifo`, `juce::Thread`/`std::thread`, `juce::String`).

### Mixxx Subsystem Reuse Matrix

| Mixxx Subsystem (`mixxxdj/mixxx`) | Proven Capability We Reuse Directly | MiniScratch Integration & Upgrade |
|---|---|---|
| `src/controllers/engine/` (`scratchEnable`, `scratchTick`, `Rotary` alpha-beta filter) | Battle-proven vinyl slipmat & velocity observer | Port directly into `VinylPhysicsEngine` + add SC500 Sticker-Drift clamping |
| `src/controllers/hid/` (`HidDevice`, `HidIoThread`, `HidEnumerator`) | Cross-platform `hidapi` polling, Linux `hidraw` dedup, HID packet parsing | Port polling & report parser directly over `hidapi` (`std::thread` + lock-free SPSC queue) |
| `res/controllers/Numark_*` (`DJ2GO2 Touch`, `Mixtrack Pro FX`, SysEx `F0 00 20 7F 03 01 F7`) | Exact Numark/inMusic MIDI status bytes, 14-bit MSB/LSB, LED velocities, SysEx handshake | Adapt directly into `MixtrackGoMap` + validate against real Mixtrack Go in Phase 0 |
| `src/engine/bufferscalers/` (`EngineBufferScaleLinear`, `EngineBufferScaleBungee`, `EngineBufferScaleRubberBand`) | Scratch variable-rate scaling & Keylock switching | Upgrade linear scratch path → **4-pt Cubic Hermite**; directly reuse **Bungee / RubberBand** for Keylock |
| `src/engine/enginexfader.cpp` & `src/engine/effects/builtin/` | Crossfader curve math + Filter, Echo, Phaser, Flanger, Tremolo, Brake DSP | Upgrade crossfader → **per-sample battle cut-in**; port Mixxx built-in FX directly into `BattleFXRack` |
| `src/engine/channels/enginedeck.cpp` (Stems PR `#13116` / `.stem.mp4`) | Multi-stream NI Stems decoding & per-stem gain/mute routing | Directly reuse 4-stem mixing pipeline + `FFmpeg` multi-stream `.stem.mp4` decoder (now unrestricted on iOS too!) |
| `src/engine/cachingreader/` | Lock-free background chunk streaming for long tracks | Port lock-free chunk worker onto `juce::TimeSliceThread` + `AbstractFifo` |

---

## 7. Platform-Specific Architecture (Headful & Headless)

### 7.1 macOS & Windows (Standalone, VST3, AU)

| Target | Formats | Audio / MIDI / HID Stack | UI Renderer |
|---|---|---|---|
| **macOS** (Apple Silicon + Intel Universal) | **Standalone (.app)**, **VST3**, **AU (AUv2)** *(+ optional CLAP)* | CoreAudio, CoreMIDI (USB + BLE-MIDI), IOKit `hidapi` | **Visage 60fps Metal** (embedded via `JuceVisageBridge`) or JUCE CoreGraphics fallback |
| **Windows** (`x64` / `ARM64`) | **Standalone (.exe)**, **VST3** *(No AU — macOS only)* | ASIO / WASAPI Exclusive (sub-3ms), WinRT MIDI (USB + BLE), Win32 `hidapi` | **Visage Direct3D11/Vulkan** or JUCE Direct2D 60fps UI |

- **Headless CLI Mode on Desktop:** Both desktop Standalones support `--headless --device "Mixtrack Go" --bank ~/MiniScratch` for automated testing, CI audio-regression null tests, and minimal-CPU live rigs.
- **VST3/AU DAW Integration Specifics:**
  - Compiled as a **Synth / Instrument** (`IS_SYNTH TRUE`, `NEEDS_MIDI_INPUT TRUE`, `PRODUCES_MIDI_OUTPUT TRUE`) so Ableton Live, Logic Pro, FL Studio, and Reaper treat it as a playable/recordable MIDI instrument with stereo audio output (plus optional multi-out buses: `Main Out`, `Scratch Deck Isolated`, `Beat Deck Isolated` for per-deck DAW mixing!).
  - Supports **DAW Host Sync** (`AudioPlayHead`): Beat/Looper deck automatically locks to host BPM & bar phase, and Fade FX / Dub Echo / Transformer Gate sync cleanly to the DAW grid.
  - Built-in **Visage Destruction Safety:** Strictly stops Metal display link / `juce::Timer` before tearing down `visage::ApplicationWindow` to guarantee zero DAW host crashes on plugin close/reopen.

### 7.2 Raspberry Pi Headless Portablism Appliance (`miniscratchd`)

Turns a **$15 Raspberry Pi Zero 2 W** (or Pi 4 / Pi 5) + **$99 Mixtrack Go** + **USB power bank** into a **true SC500-class standalone scratch rig** with 2 decks, Stems, FX, and WAV recording:

```mermaid
flowchart LR
    PB["5V / 3A USB-C Power Bank"] -->|Power| PI["Raspberry Pi Zero 2 W / Pi 4\n(Headless miniscratchd + RT Kernel)"]
    USBSTICK["Micro USB Flash Drive\n/beats  /samples  /stems\n/recordings  miniscratch.json"] -->|Hot-Plug udev| PI
    PI <-->|"Single USB-C Cable\nAudio (24b/48k 4-ch) + MIDI/HID + Power"| MTG["Numark Mixtrack Go"]
    MTG -->|3.5mm Main Out| SPK["Portable Speaker / PA"]
    MTG -->|3.5mm Cue Out| HP["Headphones (PFL + Audio Cues)"]
    PI -.->|"Optional Wi-Fi AP\nhttp://miniscratch.local:8080"| PHONE["Phone Browser Config UI"]
```

- **Zero-GUI Headless Binary:** Built with CMake option `-DMINISCRATCH_HEADLESS=ON`. Links *only* `juce_core`, `juce_events`, `juce_audio_basics`, `juce_audio_devices` (`JUCE_ALSA=1`, `JUCE_JACK=0`), `juce_audio_formats`, `juce_dsp`, and `hidapi` (`hidraw`). **Zero X11, Wayland, OpenGL, or GTK dependencies!**
- **Ultra-Low-Latency Linux Audio:**
  - Direct ALSA hardware open (`hw:CARD=MixtrackGo,DEV=0`, `48 kHz`, `64–128` frames × `2` periods = **`2.7–5.3 ms` round-trip**).
  - Systemd service runs with `CPUSchedulingPolicy=fifo`, `CPUSchedulingPriority=90`, `LimitMEMLOCK=infinity`, CPU governor locked to `performance`.
  - Read-only root filesystem (OverlayFS) so users can **unplug the power bank safely at any time without corrupting the SD card!** Only the removable FAT32/exFAT USB stick is mounted read-write (with atomic WAV flush on recording stop).
- **USB Stick Folder & Config Convention (Direct SC500 Ergonomics):**
  ```text
  /media/usb/
  ├── samples/          # Deck 1 skipless scratch sentences (.wav, .mp3, .flac, .aiff)
  ├── beats/            # Deck 2 portablism looper beats
  ├── stems/            # .stem.mp4 or 4-WAV stem packs
  ├── recordings/       # Auto-saved 24-bit/48kHz session WAVs (Shift + Cue 2)
  └── miniscratch.json  # Human-editable config (cutIn, hamster, dualCut, cutBeat, pitchRange, midiMap)
  ```
- **Screen-Free Feedback (Audio Cues + Hardware LED Choreography):**
  - **Headphone-Only Audio Cues:** Subtle synthesized musical chirps on Ch 3–4 (never leaked to Main Out!) confirm boot-ready, sample switched, pitch range (`1–4` rising pings for `±8/16/50/100%`), calibration saved, and recording start/stop.
  - **Mixtrack Go LED Language:** Pads 1–4 double as a bank indicator & quick VU meter; Deck 2 `Cue` pulses slowly while recording WAV; `Sync` blinks fast in `±100%` ultra-pitch; `Acapella`/`Instrumental` confirm active stems or hamster/jog-reverse states.
- **Optional Embedded Web Companion (`http://miniscratch.local:8080`):**
  - Pi broadcasts a local Wi-Fi hotspot (`MiniScratch-Go`) or connects to home Wi-Fi. Opening a phone browser exposes an ultra-lightweight single-page control panel for visual fader calibration, drag-and-drop sample uploads, stem toggling, and downloading recorded WAV takes!

### 7.3 iOS & iPadOS (Docked Controller + Touch Scratch App / AUv3)

- **Targets:** Universal **iOS + iPadOS Standalone App** + **AUv3 Instrument Extension** (for AUM, Loopy Pro, Logic Pro for iPad, GarageBand).
- **Dual Connection Modes:**
  1. **USB-C Direct (iPad / iPhone 15+):** Plug Mixtrack Go straight into USB-C → automatic 24-bit/48 kHz 4-ch audio (Main + Headphone Cue!) + ultra-low-latency USB-MIDI.
  2. **Wireless Bluetooth LE MIDI (Power Bank Mode):** One-tap **"Pair Mixtrack Go (BLE)"** button invoking `juce::BluetoothMidiDevicePairingDialogue` (`CABTMIDICentralViewController`). Audio routes out of iPhone/iPad headphone adapter, AirPlay/wired speaker, or built-in speakers.
- **Two Adaptive UI Experiences:**
  - **Docked Telemetry Mode (Phone in Mixtrack Go's Bundled Stand):** Maximizes visibility at arm's length — dual giant spinning vinyl stickers, bold scrolling RGB waveforms, Hot Cue badges, active Pad Mode banner, live Crossfader Cut-In meter, and Stems toggles.
  - **Touch Scratch Mode (No Controller / Shinobi-Style):** Full multi-touch capacitive platter disc with slipmat physics + ultra-responsive **Virtual Battle Crossfader** (with customizable left/right hand Flip Mode) + **Transformer Buttons** + **Pitch Synth Pads**.
- **Sample Management:** Native iOS `UIDocumentPickerViewController` + `UISupportsDocumentBrowser` for **Files.app / iCloud Drive / USB-C Flash Drives**, plus a bundled starter library of skipless scratch sentences and portablism looper beats!
- **Local Xcode Build & Device Deployment (No App Store Needed):**
  - The GitHub repo will ship a turnkey `./scripts/build_ios.sh` + README guide so any user can compile and sideload directly onto their iPhone/iPad with Xcode (works with a **free Apple ID Personal Team** or a standard Developer account):
    1. Generate the iOS Xcode project via CMake (`cmake -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_DEPLOYMENT_TARGET=15.5`).
    2. Open `build-ios/MiniScratch.xcodeproj` in Xcode → select your **Signing Team** (free Apple ID or Developer Team) for both the `MiniScratch_Standalone` and `MiniScratch_AUv3` targets.
    3. Capabilities pre-configured in `Info.plist`/CMake: **Background Modes** (`Audio`, `Uses Bluetooth LE accessories`), `NSBluetoothAlwaysUsageDescription`, `UISupportsDocumentBrowser`, and `LSSupportsOpeningDocumentsInPlace`.
    4. Plug in iPhone/iPad via USB-C/Lightning → press **⌘R (Run)** to install both the Standalone App and AUv3 extension directly onto the device!
  - **Bonus Advantage:** Bypassing App Store review lets us ship full **GPLv3 Mixxx DSP + FFmpeg `.stem.mp4` decoding**, raw USB/MIDI diagnostics, and unrestricted local Files/USB-C drive access.

---

## 8. UI / UX Design & Visual Modes

The visual language follows a **Tactile Battle-Mixer / Dark Industrial** aesthetic engineered for dim practice rooms, live club booths, and compact DAW plugin windows (scalable `1.0×`–`2.0×` HiDPI, 60/120fps GPU rendered via Visage Metal/D3D11):

- **Color Coding for Instant Muscle Memory:**
  - **Battle Amber (`#FF6B00`)** — Deck 1 (Scratch Deck), Hot Cues, Platter Sticker Marker
  - **Electric Cyan (`#00E5FF`)** — Deck 2 (Beat / Looper Deck), BPM Sync, Waveform Highs
  - **Acid Emerald (`#10E88A`)** — Active Stems (Acapella/Instrumental), MIDI-Record Anchor Lock, Training Hit Accuracy
  - **Laser Magenta (`#FF2A85`)** — Fade FX, Transformer Gate, Cut-In Telemetry, Recording Active
- **4 Focused Views (Zero Clutter):**
  1. **Battle View (Default):** Dual Vinyl Platters with rotating cue sticker + stacked/split scrolling RGB waveforms + central **Crossfader Cut-In Curve Visualizer** + 4-Stem Matrix + 4-Pad live mode strip + Top bar (`MIDI / HID` mode switch, DAW Anchor Sync, BPM, Rec WAV, Settings).
  2. **Pitch Synth & Battle FX View:** Large playable Pitch Synth pad matrix with scale selector + live pitch-contour oscilloscope + Pad FX GO & Fade FX rack editors.
  3. **Training & Calibration View (Shinobi-Inspired):**
     - **Interactive Crossfader Calibration Wizard:** Slam left → slam right → drag Cut-In slider (`0.5%–15%`) with real-time oscilloscope showing exact open/close points and cut lag in milliseconds.
     - **Scratch Pattern Trainer:** Visualizes classic scratch cuts (Baby, Forward, Chirp, Tear, 1-Click/2-Click Flare, Crab, Orbit) as synchronized **Platter Velocity (top)** + **Fader Gate (bottom)** timelines synced to the PFL Metronome!
  4. **Library & USB Export View:** Fast crate browser (`Samples`, `Beats`, `Stems`, `Recordings`), waveform preview, offline Stem Splitter queue, and **"Export USB Stick for Raspberry Pi"** one-click sync tool!

> **Interactive Visual Mockups:** Open [`docs/presentation.html`](./presentation.html) in any browser to inspect full interactive UI mockups for Desktop VST3/AU, Pitch Synth & Training, iPhone/iPad, Raspberry Pi Web UI, and an interactive Mixtrack Go hardware control map.

---

## 9. CMake Project Structure & Real-Time Engineering Standards

Aligned with `JUCE-Plugin-Starter` (`JUCE 8.x`, C++20, FetchContent shared cache, Catch2 v3 + PluginVal):

```text
mini-scratch/
├── CMakeLists.txt                     # Multi-target root (Desktop, VST3/AU, Raspi Headless, iOS/AUv3)
├── cmake/
│   ├── PlatformMacOS.cmake            # Universal ARM64/x64, AU + VST3 + Standalone, Metal Visage
│   ├── PlatformWindows.cmake          # MSVC + Ninja, VST3 + Standalone, ASIO/WASAPI
│   ├── PlatformRaspiHeadless.cmake    # Zero-X11 console daemon (JUCE_ALSA=1, hidraw, systemd)
│   └── PlatformiOS.cmake              # iOS/iPadOS App + AUv3, CoreMIDI BLE, VisageMetalView
├── Source/
│   ├── core/                          # libminiscratch_core (100% Headless, Zero GUI Deps!)
│   │   ├── dsp/
│   │   │   ├── ScratchDeck.h/cpp          # Platter state, cue bank, loop engine, deck pipeline
│   │   │   ├── VinylPhysicsEngine.h/cpp   # Mixxx alpha-beta observer, slipmat, brake, drift-fix
│   │   │   ├── ScratchResampler.h/cpp     # 4-pt Cubic Hermite + Bungee/Signalsmith Keylock
│   │   │   ├── BattleCrossfader.h/cpp     # Sub-sample cut-in, hamster, dual-cut, cut-beat, start
│   │   │   ├── StemMixer.h/cpp            # 4-stem .stem.mp4 / WAV + Mid-Side fallback
│   │   │   ├── BattleFXRack.h/cpp         # ZDF Filter/LowEQ, Fade FX, Echo, Gate, Phaser, Brake
│   │   │   └── PitchSynthEngine.h/cpp     # Musical tone-play scale/semitone pitch engine
│   │   ├── io/
│   │   │   ├── SampleCache.h/cpp          # Lock-free RAM buffer + streaming reader
│   │   │   ├── WavSessionRecorder.h/cpp   # Lock-free FIFO → background 24-bit WAV writer
│   │   │   └── UsbLibraryScanner.h/cpp    # /samples, /beats, /stems + miniscratch.json parser
│   │   └── controller/
│   │       ├── ControlEvent.h             # 16-byte POD lock-free SPSC event struct
│   │       ├── MixtrackGoMap.h/cpp        # Complete Mixtrack Go control + LED + SysEx tables
│   │       ├── CanonicalMidiCodec.h/cpp   # Ableton-safe Ch-1 14-bit PitchBend + Anchor codec
│   │       ├── HidTransport.h/cpp         # Mixxx-derived hidapi 1 kHz background poller
│   │       └── DirectMidiTransport.h/cpp  # OS RawMIDI + BLE-MIDI direct hardware bridge
│   ├── plugin/
│   │   ├── MiniScratchProcessor.h/cpp     # juce::AudioProcessor (APVTS, MIDI/HID routing, sync)
│   │   └── MiniScratchEditor.h/cpp        # Headful UI host (Visage GPU bridge / JUCE fallback)
│   ├── ui/                                # BattleView, PitchSynthView, TrainerView, CalibrationView
│   ├── headless/
│   │   ├── main_raspi.cpp                 # Headless ALSA + udev + AudioCues + LED daemon
│   │   └── EmbeddedWebServer.h/cpp        # Optional lightweight HTTP/WS config panel (:8080)
│   └── midi_bridge/
│       └── MiniScratchMidiBridge.h/cpp    # Companion AU-MIDI-FX / Virtual MIDI port for Ableton
├── packaging/
│   ├── raspi/                             # miniscratchd.service, 99-mixtrack-go.rules, setup_pi.sh
│   └── installers/                        # macOS pkg/notarize, Windows InnoSetup
├── tests/
│   ├── ScratchPhysicsTests.cpp            # Alpha-beta stability, zero-drift, torque ramp tests
│   ├── CrossfaderCutTests.cpp             # Sub-sample cut-in, hamster, dual-cut click-free tests
│   ├── MidiDeterminismTests.cpp           # Null-test: 64-buf vs 1024-buf & mid-clip seek recall!
│   └── RealTimeSafetyTests.cpp            # Malloc-hook audit verifying zero RT allocations
└── docs/
    ├── DESIGN_PROPOSAL.md                 # This document
    └── presentation.html                  # Interactive HTML5 slide deck & UI mockups
```

### Real-Time & Quality Guardrails
- **Strict Real-Time Audio Safety:** Zero heap allocations, zero locks, zero syscalls inside `processBlock()`. Verified automatically in CI via Catch2 RT allocation-trap tests.
- **Deterministic MIDI Playback Regression Suite:** Automated Catch2 test plays a recorded complex scratch routine (chirp + 2-click flare + cue jump + pitch synth) through `MiniScratchProcessor` at `64`, `256`, and `1024` sample buffers — asserting **sample-exact null cancellation (`< -90 dBFS` residual)** and exact state recovery after mid-clip seeking!
- **Static Analysis & Validation:** `clang-tidy`, `cppcheck`, PluginVal (strictness 10) for VST3/AU, and AUVal (`auval -v aumu ...`) on macOS.

---

## 10. Phased Implementation Roadmap & Open Decisions

### Phased Delivery Plan

| Phase | Milestone | Key Deliverables |
|---|---|---|
| **Phase 0** *(Week 1)* | **Hardware Probe & Protocol Capture** | Plug physical Numark Mixtrack Go into macOS/Linux (`lsusb -v`, `amidi`, `ioreg`, SysEx sniff); record exact VID/PID, confirm USB-MIDI vs vendor HID endpoints, exact CC/Note/LED hex tables, jog `intervalsPerRev`, and 14-bit vs 7-bit control resolution. Transition repo `LICENSE` to `GPL-3.0-or-later` for direct Mixxx reuse. |
| **Phase 1** *(Weeks 2–4)* | **Core DSP Engine + Standalone MVP** | Build `libminiscratch_core` (porting Qt-free Mixxx scratch observer, `hidapi` poller, crossfader, and resampler upgraded to 4-pt Cubic Hermite): `VinylPhysicsEngine`, `ScratchResampler`, sub-sample `BattleCrossfader` (with Cut-In calibration, Hamster, Dual-Cut), 4 Hot Cues, `±100%` Ultra-Pitch, Direct Hardware Mode, and macOS/Windows Standalone. |
| **Phase 2** *(Weeks 5–7)* | **MIDI Mode, Ableton Live Mastery & VST3/AU** | Implement `CanonicalMidiCodec` (Ch-1 safe, 14-bit Pitch Bend + Anchor Sync), sample-accurate `MiniScratchProcessor` (VST3 + AU), companion `MiniScratch MIDI Bridge`, APVTS automation mirroring, and passing **64↔1024-sample determinism null tests** inside Ableton Live & Logic Pro. |
| **Phase 3** *(Weeks 8–9)* | **Raspberry Pi Headless Appliance** | Compile zero-X11 `miniscratchd`, configure `systemd` RT scheduling + ALSA `hw:MixtrackGo` + `udev` USB-stick auto-mount (`/samples`, `/beats`, `/stems`, `/recordings`), headphone audio cues, hardware LED choreography, and embedded Web UI (`:8080`). |
| **Phase 4** *(Weeks 10–12)* | **GPU Battle UI, Pitch Synth, Stems & FX** | Full Visage GPU UI (Battle View, Cut-In Oscilloscope, Training Mode with Metronome/Pattern Guides), Mixxx-derived 4-Stem mixer (`.stem.mp4` via FFmpeg + Mid-Side fallback for Acapella/Instrumental), Fade FX, Pad FX GO (Transformer Gate, Echo, Brake, Reverse), and Pitch Synth Tone-Play. |
| **Phase 5** *(Weeks 13–15)* | **iOS / iPadOS Local Xcode App + AUv3 & Polish** | iOS/iPadOS target with `VisageMetalView`, BLE-MIDI pairing (`CABTMIDICentralViewController`), Docked Phone-Stand Telemetry UI, Touch Platter + Virtual Battle Fader, Files.app/USB-C browser, turnkey `./scripts/build_ios.sh` + Xcode local deploy guide, PluginVal/AUVal certification, and desktop installers. |

### Locked Decisions & Remaining Questions for Review

- **Locked ✓ — Direct Mixxx Reuse + Local Xcode iOS Deploy (`GPL-3.0-or-later`):** No official App Store distribution required; we directly leverage Qt-decoupled `mixxxdj/mixxx` DSP, HID, FX, and Stems modules across all 5 platforms, with turnkey GitHub instructions to build locally and deploy to iOS/iPadOS devices via Xcode.

**4 Open Technical Decisions Before Scaffolding:**
1. **UI Framework Choice:** Should we build the headful UI using **Visage GPU (Metal/D3D11)** via your `juce-visage` toolchain for 60/120fps silky platters and waveforms, or **pure JUCE Graphics/OpenGL** for simpler Windows/Linux parity?
2. **Physical Hardware Access for Phase 0:** Do you already have a **Numark Mixtrack Go** on hand so we can run a quick USB/MIDI/HID descriptor capture script in Phase 0 to lock down exact VID/PID, jog tick resolution, and LED byte tables?
3. **Ableton Single-Track Ergonomics:** For Ableton Live single-track recording, would you prefer shipping the **lightweight MIDI Bridge / AU MIDI-FX** alongside the plugin, relying on **Ableton MPE Mode**, or supporting **both** seamlessly?
4. **Raspberry Pi Target Hardware:** Are you targeting a **Raspberry Pi Zero 2 W** (ultra-tiny battery build) or **Pi 4 / Pi 5** (headroom for real-time stems + Web UI + higher polyphony)? *(Our headless design scales cleanly across all of them!)*
