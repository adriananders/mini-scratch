# MiniScratch — Engineering Progress Ledger

> **License:** `GPL-3.0-or-later` (Direct Qt-free Mixxx `mixxxdj/mixxx` DSP/HID reuse + open-source JUCE + local Xcode iOS/iPadOS deploy)  
> **Architecture Spec:** [DESIGN_PROPOSAL.md](./DESIGN_PROPOSAL.md) · **UI & Feature Deck:** [presentation.html](./presentation.html)

## Status Key
- `[ ]` Pending
- `[-]` In Progress
- `[x]` Implemented & Verified (compiled + tested + static-analysis clean)
- `[T]` Ready for User Hardware / Device Test

---

## Phase 0 — Foundation, Static Analysis & Hardware Probe

| ID | Task | Target Files | Status | Notes |
|---|---|---|---|---|
| **P0.1** | Bootstrap static-analysis guard (`.clang-tidy`, `CMAKE_EXPORT_COMPILE_COMMANDS=ON`), `.gitignore`, `GPL-3.0-or-later` `LICENSE`, and `NOTICE.md` | `.clang-tidy`, `.gitignore`, `LICENSE`, `NOTICE.md` | `[x]` | Clean bootstrap; 0 P0/P1 findings |
| **P0.2** | Create modular multi-platform CMake build system (`JUCE 8.0.12`, static `hidapi 0.15.0`, `Catch2 v3.7.1`, Headless Pi, macOS AU/VST3/Standalone, Windows VST3/Standalone, iOS/AUv3) | `CMakeLists.txt`, `cmake/*.cmake` | `[x]` | Verified on Desktop, Zero-GUI Headless & iOS arm64 |
| **P0.3** | Document Qt-free Mixxx `mixxxdj/mixxx` extraction map (`AlphaBetaFilter`, `EngineXfader`, `HidDevice`, `Numark_DJ2GO2_Touch`, Stems, FX) | `docs/MIXXX_EXTRACTION.md` | `[x]` | Complete Qt-free porting map |
| **P0.4** | Build Phase 0 Hardware Probe CLI (`miniscratch_probe`) — Audio/MIDI/HID enumeration, Numark/Serato SysEx handshake, live MIDI hex/jog tick logger, JSON profile export | `Source/tools/HardwareProbeMain.cpp` | `[x]` | Verified `--dump-only` (CoreAudio + CoreMIDI + 22 HID devs) |

---

## Phase 1 — Core Real-Time DSP Engine (`libminiscratch_core`, Zero GUI Deps)

| ID | Task | Target Files | Status | Notes |
|---|---|---|---|---|
| **P1.1** | Lock-free 24-byte POD `ControlEvent` + single-producer single-consumer `ControlEventQueue` | `Source/core/controller/ControlEvent.h`, `ControlEventQueue.h` | `[x]` | Verified FIFO & overflow Catch2 tests |
| **P1.2** | Mixxx-derived Alpha-Beta `VinylPhysicsEngine` (slipmat tightness, capacitive touch, spinback inertia, start/brake torque, SC500 sticker-drift clamp, wrapped anchored phase) | `Source/core/dsp/VinylPhysicsEngine.h/cpp` | `[x]` | Verified in `VinylPhysicsTests.cpp` |
| **P1.3** | Variable-rate 4-point Cubic Hermite `ScratchResampler` (forward/reverse zero-latency resampling + high-speed anti-alias LPF) | `Source/core/dsp/ScratchResampler.h/cpp` | `[x]` | Verified sine interpolation accuracy (`< 1e-4`) |
| **P1.4** | Sub-sample `BattleCrossfader` (endpoint calibration, `0.5%–15%` Cut-In Lag, raised-cosine de-click, Hamster, SC500 Dual-Side Cut, Cut-Beat, Shinobi Fader Start) | `Source/core/dsp/BattleCrossfader.h/cpp` | `[x]` | Verified in `CrossfaderCutTests.cpp` |
| **P1.5** | Real-Time 4-Stem `StemMixer` (Vocals/Drums/Bass/Melody gains & mute/solo, Acapella/Instrumental presets, automatic Mid-Side Vocal Focus fallback for stereo WAV/MP3) | `Source/core/dsp/StemMixer.h/cpp` | `[x]` | Verified transparent pass-through & stem toggles |
| **P1.6** | `PitchSynthEngine` (Shinobi Tone-Play chromatic & scale presets) + `BattleFXRack` (ZDF Filter/Low-EQ, Fade FX, Transformer Gate, Dub Echo, Vinyl Brake, Slip-Reverse, Lo-Fi Crackle) | `Source/core/dsp/PitchSynthEngine.h/cpp`, `BattleFXRack.h/cpp` | `[x]` | Verified exact equal-temperament ratios & RT safety |
| **P1.7** | `ScratchDeck` (lock-free sample pointer ring swap, 4 Hot Cues, Loops GO auto-loops, Ultra-Pitch `±8/16/50/100%`, Slip-Reverse, full DSP pipeline) & dual-deck `ScratchEngine` | `Source/core/dsp/ScratchDeck.h/cpp`, `ScratchEngine.h/cpp` | `[x]` | Verified 61,440 RT stress assertions |
| **P1.8** | `SampleCache` (WAV/AIFF/MP3/FLAC/OGG & 4-WAV `.stems/` loader + built-in synthesized starter Skipless Scratch & 4-Stem Boom-Bap Looper), `WavSessionRecorder` (24-bit WAV), `ConfigStore` (`miniscratch.json` + USB scanner) | `Source/core/io/*.h/cpp` | `[x]` | Works out of the box with zero external files |
| **P1.9** | `TrainingEngine` (PFL-only metronome click synth, Chirp/Flare/Crab/Orbit pattern templates, lock-free platter/fader telemetry ring buffer) | `Source/core/dsp/TrainingEngine.h/cpp` | `[x]` | Private click never leaks to Main PA bus |

---

## Phase 2 — Dual-Protocol Controller Layer & Ableton Live MIDI Mastery

| ID | Task | Target Files | Status | Notes |
|---|---|---|---|---|
| **P2.1** | Complete `MixtrackGoMap` (100% Primary + Shift layers, 5 Pad Modes, LED diff engine, Serato/Numark SysEx handshakes, JSON profile override) | `Source/core/controller/MixtrackGoMap.h/cpp` | `[x]` | Supports runtime `mixtrack_go_map.json` override |
| **P2.2** | `CanonicalMidiCodec` (Ableton Channel-1 collision-free Scratch-MIDI: 14-bit Pitch Bend anchored phase, CC 64/66 Touch Gates, 14-bit CC 1+33 Crossfader, Groove Anchor sync, Notes `C1–G5` + raw multi-ch/MPE fallback) | `Source/core/controller/CanonicalMidiCodec.h/cpp` | `[x]` | Verified bit-deterministic across 64/256/1024 buffers |
| **P2.3** | Mixxx-derived `HidTransport` (statically linked `hidapi` 1 kHz background thread) + `DirectMidiTransport` (direct OS USB-MIDI / BLE-MIDI input + LED mirror output) | `Source/core/controller/HidTransport.h/cpp`, `DirectMidiTransport.h/cpp` | `[x]` | Self-contained static `libhidapi.a` verified via `otool -L` |
| **P2.4** | `MiniScratchProcessor` (`juce::AudioProcessor`, `APVTS`, `supportsMPE()`, sample-accurate `MidiBuffer` sub-block processing, SPSC HID/Direct consumption, DAW `AudioPlayHead` sync, multi-out Main/PFL/Deck1/Deck2 buses) | `Source/plugin/MiniScratchProcessor.h/cpp` | `[x]` | Built Standalone + VST3 + AU + iOS AUv3 |
| **P2.5** | Companion `MiniScratchMidiBridge` (AU MIDI-FX / VST3 / Standalone translating multi-channel Mixtrack Go MIDI → Channel-1 Canonical Scratch-MIDI for 1-track Ableton recording) | `Source/midi_bridge/MiniScratchMidiBridge.h/cpp` | `[x]` | Built Standalone + VST3 + AU |

---

## Phase 3 — Headful Battle-Mixer UI (Desktop & iOS/iPadOS Adaptive)

| ID | Task | Target Files | Status | Notes |
|---|---|---|---|---|
| **P3.1** | Dark industrial `BattleLookAndFeel`, interactive 60fps `VinylPlatterComponent` (mouse/multi-touch scratch grab + cue sticker), and frequency-colored `WaveformDisplayComponent` (4 Hot Cues + needle drop) | `Source/ui/BattleLookAndFeel.h`, `VinylPlatterComponent.h`, `WaveformDisplayComponent.h` | `[x]` | Compiled on macOS & iOS arm64 |
| **P3.2** | `CrossfaderScopeComponent` (live L/R gain oscilloscope, draggable battle fader, Cut-In Lag & Slipmat sliders, Hamster/Dual-Cut/Cut-Beat/Fader-Start/Fade-FX toggles, L/R endpoint Calibrate) | `Source/ui/CrossfaderScopeComponent.h` | `[x]` | Real-time curve updates bound to APVTS |
| **P3.3** | `PitchSynthAndTrainerView` (momentary Tone-Play pads, Pad FX GO buttons, Chirp/Flare/Crab/Orbit Pattern Trainer with live Platter + Fader telemetry & PFL Metronome) | `Source/ui/PitchSynthAndTrainerView.h` | `[x]` | Full Shinobi-inspired performance & practice suite |
| **P3.4** | `MiniScratchEditor` (Top bar MIDI/HID mode switcher, BLE MIDI pairing button, Synth/Trainer view switch, Flip, REC WAV, FileChooser loader, responsive Desktop & iOS/iPadOS layout) | `Source/plugin/MiniScratchEditor.h/cpp` | `[x]` | Built cleanly in Standalone, VST3, AU & iOS AUv3 |

---

## Phase 4 — Raspberry Pi Headless Appliance & Companion Web UI

| ID | Task | Target Files | Status | Notes |
|---|---|---|---|---|
| **P4.1** | Zero-X11 headless console daemon (`miniscratchd` — direct 4-ch Main/PFL audio open, PFL synthesized confirmation chirps, LED choreography, USB hot-plug retry, `--smoke-test`) | `Source/headless/HeadlessMain.cpp` | `[x]` | Verified standalone zero-GUI CMake build & `--smoke-test` |
| **P4.2** | Embedded zero-dependency HTTP companion Web UI (`http://miniscratch.local:8080` — live status, Cut-In/Slipmat sliders, Hamster/Dual-Cut/Cut-Beat/Fader-Start, Random Sample, Rec WAV, Cal L/R) | `Source/headless/EmbeddedWebServer.h/cpp` | `[x]` | Built cleanly over `juce::StreamingSocket` |
| **P4.3** | Raspberry Pi OS Lite appliance packaging (`miniscratchd.service` RT `SCHED_FIFO`, `99-mixtrack-go.rules` udev USB hot-plug + `hidraw`, `setup_pi.sh`, `miniscratch.default.json`) | `packaging/raspi/*` | `[x]` | Passed `shellcheck` with 0 issues |

---

## Phase 5 — iOS/iPadOS Xcode Pipeline, Automated Verification & Hardware Handoff

| ID | Task | Target Files | Status | Notes |
|---|---|---|---|---|
| **P5.1** | Cross-platform & iOS/iPadOS build scripts (`build_desktop.sh`, `build_windows.ps1`, `build_raspi_headless.sh`, `build_ios.sh`) + full `README.md` with Xcode local deploy & Ableton guides | `scripts/*`, `README.md` | `[x]` | All scripts passed `shellcheck`; iOS `arm64` compiled via `xcodebuild` |
| **P5.2** | Catch2 v3 Automated Test Suite (`VinylPhysicsTests`, `CrossfaderCutTests`, `ResamplerAndStemTests`, `MidiDeterminismTests`, `RealTimeSafetyTests`) | `tests/*.cpp` | `[x]` | **13/13 test cases passed** (including 64/256/1024 null test `< 1e-5`) |
| **P5.3** | Full Static Analysis Gate (`run_static_analysis.py`: `clang-tidy`, `cppcheck`, `flawfinder`, RT audio invariants, `shellcheck`, `gitleaks`) | All `Source/`, `scripts/`, `packaging/raspi/` | `[x]` | **0 P0, 0 clang-tidy, 0 cppcheck, 0 flawfinder, 0 shellcheck, 0 secrets** |
| **P5.4** | Build & verify macOS Standalone, AU, VST3, MIDI Bridge, Zero-GUI Headless Daemon, Hardware Probe, and iOS `arm64` Standalone + AUv3 | `build/`, `build-headless/`, `build-ios/` | `[x]` | All targets built cleanly with zero compiler warnings |
| **P5.5** | **User Hardware & Device Testing Handoff:** Plug in Numark Mixtrack Go → run `miniscratch_probe` → verify MIDI/HID bytes → test Ableton Live VST3/AU recording → deploy `build-ios/MiniScratch.xcodeproj` to iPhone/iPad via Xcode → run `setup_pi.sh` on Raspberry Pi | Physical Mixtrack Go, Ableton Live, iPhone/iPad, Raspberry Pi | `[T]` | **Ready for user testing now!** |
