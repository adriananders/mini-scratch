# Mixxx (`mixxxdj/mixxx`) Qt-Free Porting & Extraction Map

MiniScratch is licensed under **GPL-3.0-or-later** and leverages proven DJ algorithms and hardware protocol knowledge from **Mixxx** (`https://github.com/mixxxdj/mixxx`, GPLv2+) while remaining **100% Qt-free** so it builds cleanly as a JUCE VST3/AU/AUv3 plugin, an iOS/iPadOS Xcode app, and a zero-X11 Raspberry Pi headless daemon.

| Mixxx Reference Module | MiniScratch Qt-Free Implementation | Key Upgrades in MiniScratch |
|---|---|---|
| `src/util/alphabetafilter.h` & `controllerscriptinterfacelegacy.cpp` (`scratchEnable/Tick/Process`) | `Source/core/dsp/VinylPhysicsEngine.h/cpp` | Sample-clocked observer (no 1 ms QTimer jitter), SC500 zero-velocity sticker-drift clamp, tunable motor start/brake torque |
| `src/engine/enginexfader.cpp` (`getXfadeGains`) | `Source/core/dsp/BattleCrossfader.h/cpp` | Evaluated **per-sample** inside `processBlock()`, calibrated mechanical deadzones, `0.5%–15%` Cut-In Lag, raised-cosine de-click, Dual-Side Cut, Cut-Beat, Fader Start |
| `src/engine/bufferscalers/enginebufferscalelinear.cpp` | `Source/core/dsp/ScratchResampler.h/cpp` | Upgraded from 2-pt linear to **4-point Cubic Hermite (Catmull-Rom)** + adaptive anti-alias LPF at `|speed| > 1.5x` |
| `src/controllers/hid/` (`HidDevice`, `HidIoThread`, `HidEnumerator`) | `Source/core/controller/HidTransport.h/cpp` | Direct `hidapi` polling on `std::thread` pushing 16-byte POD events into a lock-free SPSC `ControlEventQueue` |
| `res/controllers/Numark_DJ2GO2_Touch_scripts.js` & `.midi.xml` | `Source/core/controller/MixtrackGoMap.h/cpp` | Extends Numark's proven channel/CC/SysEx conventions (`F0 00 20 7F 03 01 F7` + `F0 00 01 3F 3C 48 F7`) to Mixtrack Go's 5 pad modes, Stems, Acapella/Inst, Fade FX, and JSON-overridable Phase 0 capture |
| `src/engine/channels/enginedeck.cpp` (Stems routing) | `Source/core/dsp/StemMixer.h/cpp` | 4-stem mute/solo/gain matrix + instant zero-latency Mid-Side Vocal/Instrumental fallback for plain stereo WAV/MP3 |
| `src/engine/effects/builtin/` | `Source/core/dsp/BattleFXRack.h/cpp` | ZDF State-Variable Color Filter / Low-EQ, Fade FX transition engine, Transformer Gate, tempo-synced Dub Echo, Vinyl Brake, Lo-Fi Crackle |
