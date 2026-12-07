// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <type_traits>

namespace miniscratch
{

enum class ControlId : uint16_t
{
    None = 0,

    // Platter & Scratch
    JogTouch = 1,          // intValue: 1=touched, 0=released
    JogDeltaTicks = 2,     // intValue: signed relative ticks (+CW, -CCW)
    JogAbsPhase14 = 3,     // intValue: 0..16383 anchored platter phase (Canonical MIDI)
    JogNudgeRim = 4,       // intValue: signed outer-rim nudge
    JogReverseToggle = 5,  // intValue: 1=toggle/on

    // Crossfader & Mixer
    CrossfaderPos = 10,    // floatValue: 0.0 (Left) .. 1.0 (Right)
    ChannelLevel = 11,     // floatValue: 0.0 .. 1.0
    MainLevel = 12,        // floatValue: 0.0 .. 1.0
    CueLevel = 13,         // floatValue: 0.0 .. 1.0
    FilterOrLowEq = 14,    // floatValue: -1.0 (LPF/Cut) .. 0.0 (Bypass) .. +1.0 (HPF/Boost)
    FilterModeToggle = 15, // intValue: toggle Filter <-> Low EQ
    PflCueToggle = 16,     // intValue: 1=toggle
    FadeFxToggle = 17,     // intValue: 1=toggle armed
    FadeFxCyclePreset = 18,// intValue: cycle Fade FX preset
    FadeFxDepth = 19,      // floatValue: 0.0 .. 1.0

    // Transport & Pitch
    PlayPause = 20,        // intValue: 1=pressed
    StutterPlay = 21,      // intValue: 1=pressed
    CueButton = 22,        // intValue: 1=pressed, 0=released
    SyncButton = 23,       // intValue: 1=pressed
    PitchFader = 24,       // floatValue: -1.0 .. +1.0 normalized
    PitchRangeCycle = 25,  // intValue: cycle +/-8, 16, 50, 100%
    KeylockToggle = 26,    // intValue: toggle keylock

    // Performance Pads & Modes
    PadModeCycle = 30,     // intValue: cycle 5 pad banks
    PadModeSelect = 31,    // intValue: 0..4 explicit bank
    HotCueTrigger = 32,    // intValue: cue index 0..3
    HotCueClear = 33,      // intValue: cue index 0..3
    AutoLoopToggle = 34,   // intValue: pad index 0..3
    LoopBankShift = 35,    // intValue: cycle Small/Normal/Large
    PadFxGate = 36,        // intValue: pad 0..3, flags bit0=pressed, bit1=shifted
    PitchSynthNote = 37,   // intValue: semitone offset (-24..+24), flags bit0=noteOn
    HotCueSliceLoop = 38,  // intValue: pad 0..3 (Shift+Pad loops only that pad slice!)

    // Stems (Mixtrack Go signature feature)
    AcapellaToggle = 40,   // intValue: 1=toggle
    InstrumentalToggle = 41,// intValue: 1=toggle
    StemMuteToggle = 42,   // intValue: stem 0..3 (Voc/Drm/Bas/Mel), flags bit1=solo
    StemGain = 43,         // intValue: stem 0..3, floatValue: 0.0..1.0

    // Portablism Modes (SC500 + Shinobi)
    HamsterToggle = 50,
    DualCutToggle = 51,
    CutBeatToggle = 52,
    FaderStartToggle = 53,
    FlipModeToggle = 54,
    TopologyToggle = 55,   // Split <-> Dual Battle
    MetronomeToggle = 56,
    RecordWavToggle = 57,
    CutInLag = 58,         // floatValue: 0.005 (razor battle cut) .. 0.50 (linear crossfade)

    // Library & Anchor Sync
    BrowseDelta = 60,      // intValue: signed steps
    BrowsePush = 61,       // intValue: 1=short, 2=long
    LoadTrack = 62,        // intValue: 1=load, 2=instant-double
    RandomSample = 63,     // intValue: 1=trigger
    SampleSlotSelect = 64, // intValue: program/slot index 0..127
    GrooveAnchorSync = 65  // intValue: anchor cue/slot, floatValue: normalized pos 0..1
};

enum class PadBank : uint8_t
{
    HotCues = 0,
    LoopsGo = 1,
    PadFxGo = 2,
    PitchSynth = 3,
    Stems = 4
};

enum class StemIndex : uint8_t
{
    Vocals = 0,
    Drums = 1,
    Bass = 2,
    Melody = 3,
    Count = 4
};

enum class DeckTopology : uint8_t
{
    PortablismSplit = 0, // Deck 0 = Scratch, Deck 1 = Beat/Looper
    DualBattle = 1       // Both decks full scratch decks
};

enum class InputMode : uint8_t
{
    MidiDawRecord = 0,   // Host MidiBuffer (Ableton/DAW recordable)
    HidDirect = 1        // Direct OS HID/RawMIDI exclusive bypass
};

// Fixed-size 24-byte trivially copyable POD event for lock-free SPSC queues.
struct ControlEvent
{
    uint64_t timestampNs { 0 };
    float floatValue { 0.0f };
    int32_t intValue { 0 };
    ControlId id { ControlId::None };
    uint8_t deck { 0 };         // 0 = Deck 1, 1 = Deck 2, 0xFF = Global/Mixer
    uint8_t flags { 0 };        // bit0: pressed/active, bit1: shift/alt
    int32_t sampleOffset { 0 }; // Sample-accurate offset inside processBlock()
};

static_assert(std::is_trivially_copyable_v<ControlEvent>,
              "ControlEvent must remain trivially copyable for lock-free audio handoff");

} // namespace miniscratch
