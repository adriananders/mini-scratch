# MiniScratch Virtual Crate & Deck Preset Format (`v2`)

MiniScratch uses a single portable JSON project file (`.mscratch.json`, default `default_crate.mscratch.json`) across **macOS, Windows, Steam Deck Linux, iOS/iPadOS, and Raspberry Pi headless (`miniscratchd`)**.

A **Virtual Crate Project** bundles:
1. An ordered queue of **per-deck scratch presets** (audio source, cue points, pitch/octave/snap/scale/polarity, slipmat, tape-stop, filter, stems, pad bank),
2. The **Main Shared Configuration** (`sharedConfig`: main/cue levels, crossfader cut-in/calibration/curve, Hamster, Mix Mode, per-deck crossfader routing, Fader Start, Flip Mode, Fade FX, topology, BPM), and
3. The last active preset indices on Deck 1 and Deck 2 (`activeDeckPresets`).

Both **Standalone** and **Headless (`miniscratchd`)** automatically record the last opened/saved crate path in `miniscratch.json` (`lastCratePath`) and reopen it on next launch.

Hardware navigation with the MixTrack Go **Browse Wheel** strictly scrolls through the queued presets in the active crate:

- **Turn Browse Wheel (`BF 00`)**: Scroll selection through presets in the active Virtual Crate.
- **Push Browse Wheel (`9F 07`)**: Toggle instant audio preview of the highlighted preset (starts at its Cue 1 / Temp Cue; routes privately to Cue/Headphones when configured, or monitors on Main).
- **Press Load 1 (`9F 02`) / Load 2 (`9F 03`)**: Load the highlighted preset (audio sample + cue points + full deck configuration) onto Deck 1 or Deck 2 without disturbing the other deck.

---

## JSON Schema (`schemaVersion: 2`)

> Backward-compatible with `v1` files (when `sharedConfig` is omitted, current mixer settings are preserved).

```json
{
  "schemaVersion": 2,
  "name": "Default Battle Crate",
  "selectedIndex": 0,
  "activeDeckPresets": [0, 1],
  "sharedConfig": {
    "mainLevel": 0.9,
    "cueLevel": 0.85,
    "cutInLag": 0.015,
    "calMin": 0.02,
    "calMax": 0.98,
    "curveMode": 0,
    "hamster": false,
    "mixMode": false,
    "deck1UseCrossfader": true,
    "cutBeat": false,
    "faderStart": false,
    "flipMode": false,
    "fadeFxArmed": false,
    "fadeFxPreset": 0,
    "topology": 0,
    "hostBpm": 92.0
  },
  "presets": [
    {
      "id": "skipless-scratch-01",
      "name": "01 · Skipless Scratch Sentence",
      "tags": "scratch,skipless,vocal",
      "audioSource": {
        "kind": "builtin_scratch",
        "path": "",
        "bpm": 92.0
      },
      "cuePoints": {
        "hotCues": [0.0, 0.25, 0.5, 0.75],
        "padLabels": ["C1 AHH", "C2 FRESH", "C3 BEEP", "C4 YEAH"],
        "tempCueNorm": 0.0,
        "loopWholeTrack": true,
        "initialSliceLoopPad": -1
      },
      "pitch": {
        "mode": "percent",
        "rangePercent": 100.0,
        "octaveRange": 2,
        "pitchSnap": false,
        "scale": "Chromatic",
        "polarityInverted": false,
        "initialPitchNormalized": 0.0
      },
      "vinyl": {
        "slipmatTightness": 0.85,
        "brakeTimeSec": 0.28,
        "startTimeSec": 0.09,
        "jogReverse": false
      },
      "mixerAndFx": {
        "channelLevel": 0.9,
        "filterKnob": 0.0,
        "lowEqMode": false,
        "routeToCrossfader": true,
        "defaultPadBank": "HotCues",
        "stemMuted": [false, false, false, false],
        "acapella": false,
        "instrumental": false,
        "pitchSynthSemitones": [0, 3, 5, 7]
      }
    }
  ]
}
```

### Field Reference

| Section | Field | Type / Values | Notes |
|---|---|---|---|
| Root | `schemaVersion` | `int` (`2`) | Forward/backward-compatible schema version (`v1` still loads cleanly) |
| Root | `name` | `string` | Virtual Crate project display name |
| Root | `selectedIndex` | `int` | Highlighted preset index for Browse wheel |
| Root | `activeDeckPresets` | `int[2]` | Preset indices automatically reloaded onto `[Deck 1, Deck 2]` on reopen |
| Root | `sharedConfig` | `SharedConsoleConfig` | Main shared mixer/crossfader settings (`mainLevel`, `cueLevel`, `cutInLag`, `calMin`, `calMax`, `curveMode`, `hamster`, `mixMode`, `deck1UseCrossfader`, `cutBeat`, `faderStart`, `flipMode`, `fadeFxArmed`, `fadeFxPreset`, `topology`, `hostBpm`) |
| Root | `presets` | `DeckPreset[]` | Ordered queue of per-deck presets |
| `audioSource` | `kind` | `"file"` \| `"builtin_scratch"` \| `"builtin_looper"` | Built-in generators require no external files |
| `audioSource` | `path` | `string` | Relative to the `.mscratch.json` folder (preferred for Mac ↔ Pi ↔ iOS portability) or absolute path to a WAV/AIFF/MP3/FLAC/OGG file or 4-WAV `.stems/` folder |
| `audioSource` | `bpm` | `number` | Reference tempo (40–220 BPM) for BPM FX, auto-loops, and Sync |
| `cuePoints` | `hotCues` | `number[4]` | 4 normalized cue positions `[0.0 .. 1.0]`, or `-1.0` for unset |
| `cuePoints` | `padLabels` | `string[4]` | Custom display names shown on Pads 1–4 in Hot Cues mode |
| `cuePoints` | `tempCueNorm` | `number` | Default Cue button return position `[0.0 .. 1.0]` |
| `cuePoints` | `loopWholeTrack` | `bool` | Wrap continuously across full sample length |
| `cuePoints` | `initialSliceLoopPad` | `int` (`-1` or `0..3`) | Optionally auto-locks a single-pad slice loop immediately on load |
| `pitch` | `mode` | `"percent"` \| `"octave"` | Classic `%` mode vs. exponential musical `Octave` mode |
| `pitch` | `rangePercent` | `6, 8, 10, 16, 25, 50, 100` | Active range when `mode == "percent"` |
| `pitch` | `octaveRange` | `1..6` | Active `±N Oct` range when `mode == "octave"` |
| `pitch` | `pitchSnap` | `bool` | Fretted quantization (only active in `octave` mode) |
| `pitch` | `scale` | `string` | One of 16 tunings (`Chromatic`, `Major`, `Minor`, `Dorian`, `Mixolydian`, `Phrygian`, `Blues`, `Min Pentatonic`, `Maj Pentatonic`, `Harmonic Minor`, `Major Chord`, `Minor Chord`, `Maj7 Chord`, `Min7 Chord`, `Dom7 Chord`, `Power / 5ths`) |
| `pitch` | `polarityInverted` | `bool` | `false` = Up `-` / Down `+`; `true` = Up `+` / Down `-` |
| `pitch` | `initialPitchNormalized` | `number` (`-1.0 .. +1.0`) | Optional starting pitch position when loaded |
| `vinyl` | `slipmatTightness` | `number` (`0.0 .. 1.0`) | Loose butter-rug (`0.0`) to tight direct-drive (`1.0`) |
| `vinyl` | `brakeTimeSec` | `number` (`0.02 .. 4.0`) | Pause / tape-stop slow-down duration in seconds |
| `vinyl` | `startTimeSec` | `number` (`0.01 .. 1.0`) | Turntable motor spin-up duration in seconds |
| `vinyl` | `jogReverse` | `bool` | Reverses platter direction |
| `mixerAndFx` | `channelLevel` | `number` (`0.0 .. 1.0`) | Initial deck channel level |
| `mixerAndFx` | `filterKnob` | `number` (`-1.0 .. +1.0`) | Initial bipolar LPF/HPF or Low-EQ position |
| `mixerAndFx` | `lowEqMode` | `bool` | `false` = DJ Color Filter; `true` = Low-Shelf EQ |
| `mixerAndFx` | `routeToCrossfader` | `bool` | `true` = `XFADE` (faded/cut by crossfader); `false` = `THRU` (passthrough, always audible) |
| `mixerAndFx` | `defaultPadBank` | `"HotCues"` \| `"LoopsGo"` \| `"PadFxGo"` \| `"PitchSynth"` \| `"Stems"` | Pad bank activated when preset loads |
| `mixerAndFx` | `stemMuted` | `bool[4]` | Initial mute states for `[VOC, DRM, BAS, MEL]` |
| `mixerAndFx` | `acapella` / `instrumental` | `bool` | Quick vocal/instrumental isolation toggles |
| `mixerAndFx` | `pitchSynthSemitones` | `int[4]` | Custom 4-pad semitone intervals for Pitch Synth bank |
