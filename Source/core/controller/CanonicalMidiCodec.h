// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ControlEvent.h"
#include "MixtrackGoMap.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <cstdint>

namespace miniscratch
{

// Ableton-Safe Channel-1 Canonical Scratch-MIDI Codec:
// Solves Ableton Live's multi-channel flattening, undefined-CC drops, and relative-jog sticker drift!
//
// Channel 1 Canonical Mapping:
// - Pitch Bend (14-bit 0..16383) : Deck 1 Anchored Platter Phase (0.022 deg resolution!)
// - CC 64 (Sustain)              : Deck 1 Capacitive Touch Gate (>=64 held, <64 released)
// - CC 1 + CC 33 (Mod MSB+LSB)   : Crossfader Position (14-bit razor cut-in precision!)
// - CC 2 + CC 34 (Breath MSB+LSB): Deck 2 Anchored Platter Phase (14-bit)
// - CC 66 (Sostenuto)            : Deck 2 Capacitive Touch Gate
// - CC 4 / CC 12                 : Deck 1 / Deck 2 Pitch Fader (±100%)
// - CC 74 / CC 71                : Deck 1 / Deck 2 Bipolar Filter / Low EQ
// - CC 7 / CC 11                 : Deck 1 / Deck 2 Channel Level
// - CC 13 / CC 68                : Fade FX Depth / Armed Gate
// - CC 65 (Portamento)           : Groove Anchor Sync (Deck 1 playhead snap)
// - Notes 24..31 (C1..G1)        : Deck 1 Pad FX / Transformer Gates (duration = gate!)
// - Notes 33..35 (A1..B1)        : Deck 1 Transport (Play, Cue, Sync)
// - Notes 36..39 (C2..D#2)       : Deck 1 Hot Cues 1-4 (also stamps Groove Anchor)
// - Notes 40..43 (E2..G2)        : Deck 2 Hot Cues 1-4
// - Notes 45..47 (A2..B2)        : Deck 2 Transport (Play, Cue, Sync)
// - Notes 48..71 (C3..B4)        : Deck 1 Pitch Synth (Chromatic Tone-Play!)
// - Notes 72..75 (C5..D#5)       : Deck 1 Stems (Voc, Drm, Bas, Mel)
// - Notes 76..79 (E5..G5)        : Deck 1 Acapella / Inst, Deck 2 Acapella / Inst
class CanonicalMidiCodec
{
public:
    static constexpr int kCanonicalChannel = 1; // 1-indexed JUCE MIDI channel

    // Standard defined CCs preserved by Ableton Live, Logic Pro, FL Studio, Reaper, Bitwig
    static constexpr int kCcCrossfaderMsb = 1;
    static constexpr int kCcCrossfaderLsb = 33;
    static constexpr int kCcDeck2PhaseMsb = 2;
    static constexpr int kCcDeck2PhaseLsb = 34;
    static constexpr int kCcDeck1Pitch = 4;
    static constexpr int kCcDeck1PitchLsb = 36;
    static constexpr int kCcDeck2Pitch = 12;
    static constexpr int kCcDeck2PitchLsb = 44;
    static constexpr int kCcDeck1Level = 7;
    static constexpr int kCcDeck2Level = 11;
    static constexpr int kCcFadeFxDepth = 13;
    static constexpr int kCcMainLevel = 16;
    static constexpr int kCcCueLevel = 17;
    static constexpr int kCcCutInLag = 18;
    static constexpr int kCcDeck1PadMode = 19;
    static constexpr int kCcDeck2PadMode = 20;
    static constexpr int kCcDeck1Touch = 64;
    static constexpr int kCcGrooveAnchor = 65;
    static constexpr int kCcDeck2Touch = 66;
    static constexpr int kCcFadeFxArmed = 68;
    static constexpr int kCcDeck2Filter = 71;
    static constexpr int kCcDeck1Filter = 74;

    static constexpr int kNotePadFxBase = 24;       // C1..G1 (24..31) — Deck 1 Pad FX Gates
    static constexpr int kNoteDeck1Play = 33;       // A1
    static constexpr int kNoteDeck1Cue = 34;        // A#1
    static constexpr int kNoteDeck1Sync = 35;       // B1
    static constexpr int kNoteDeck1HotCueBase = 36; // C2..D#2 (36..39)
    static constexpr int kNoteDeck2HotCueBase = 40; // E2..G2 (40..43)
    static constexpr int kNoteDeck2Play = 45;       // A2
    static constexpr int kNoteDeck2Cue = 46;        // A#2
    static constexpr int kNoteDeck2Sync = 47;       // B2
    static constexpr int kNotePitchSynthBase = 48;  // C3..B4 (48..71), 48 = 0 st, 60 = +12 st
    static constexpr int kNoteDeck1StemBase = 72;   // C5..D#5 (72..75)
    static constexpr int kNoteDeck1Acapella = 76;   // E5
    static constexpr int kNoteDeck1Inst = 77;       // F5
    static constexpr int kNoteDeck2Acapella = 78;   // F#5
    static constexpr int kNoteDeck2Inst = 79;       // G5

    // Extended Canonical notes (>= 85, strictly above raw MixTrack Go note 0x54 = 84)
    static constexpr int kNoteDeck2PadFxBase = 85;  // 85..92 (Deck 2 Pad FX Gates)
    static constexpr int kNoteDeck2StemBase = 93;   // 93..96 (Deck 2 Stems)
    static constexpr int kNoteDeck1LoopBase = 97;   // 97..100 (Deck 1 Auto-Loops / Bank Shift)
    static constexpr int kNoteDeck2LoopBase = 101;  // 101..104 (Deck 2 Auto-Loops / Bank Shift)
    static constexpr int kNoteDeck1Pfl = 105;
    static constexpr int kNoteDeck2Pfl = 106;
    static constexpr int kNoteHamsterToggle = 107;
    static constexpr int kNoteMixModeToggle = 108;
    static constexpr int kNoteFlipModeToggle = 109;
    static constexpr int kNoteFadeFxCycle = 110;
    static constexpr int kNoteDeck1FilterMode = 111;
    static constexpr int kNoteDeck2FilterMode = 112;
    static constexpr int kNoteDeck1Load = 113;
    static constexpr int kNoteDeck2Load = 114;
    static constexpr int kNoteBrowseDelta = 115;
    static constexpr int kNoteBrowsePush = 116;
    static constexpr int kNoteDeck1Stutter = 117;
    static constexpr int kNoteDeck2Stutter = 118;
    static constexpr int kNoteDeck1PitchRange = 119;
    static constexpr int kNoteDeck2PitchRange = 120;
    static constexpr int kNoteDeck1JogReverse = 121;
    static constexpr int kNoteDeck2JogReverse = 122;
    static constexpr int kNoteRecordWav = 123;
    static constexpr int kNoteRandomSample = 124;

    void reset() noexcept;

    // Set jog resolution used when converting relative hardware ticks -> 14-bit anchored phase
    void setIntervalsPerRev(double intervalsPerRev) noexcept;

    // Encode a ControlEvent into 1 or 2 Channel-1 Canonical MIDI messages into `outMidi`
    void encodeEvent(const ControlEvent& evt, juce::MidiBuffer& outMidi, int samplePos) noexcept;

    // Decode incoming DAW MIDI message (supports Canonical Ch-1 AND auto-detects raw Mixtrack Go multi-ch!)
    bool decodeIncomingMidi(const juce::MidiMessage& msg,
                            int samplePos,
                            MixtrackGoMap& rawHardwareFallback,
                            bool acceptCanonical,
                            ControlEvent& outEvent) noexcept;

    [[nodiscard]] double getTrackedPhase01(int deck) const noexcept
    {
        return deck == 0 ? encoderPhase01_[0] : encoderPhase01_[1];
    }

private:
    void emitPhase14(int deck, int val14, juce::MidiBuffer& outMidi, int samplePos) noexcept;
    void encodeContinuousEvent(const ControlEvent& evt, int deck, juce::MidiBuffer& outMidi, int samplePos) noexcept;
    void encodeMixerCcEvent(const ControlEvent& evt, int deck, juce::MidiBuffer& outMidi, int samplePos) noexcept;
    void encodeTriggerEvent(const ControlEvent& evt, int deck, juce::MidiBuffer& outMidi, int samplePos) noexcept;
    static void encodeExtendedTriggerEvent(const ControlEvent& evt, int deck, juce::MidiBuffer& outMidi, int samplePos) noexcept;
    bool decodeCanonicalController(int cc, int val, ControlEvent& outEvent) noexcept;
    static bool decodeExtendedController(int cc, int val, ControlEvent& outEvent) noexcept;
    bool decodeCanonicalNote(int note, int vel, bool down, ControlEvent& outEvent) noexcept;
    static bool decodeCanonicalDownNote(int note, int vel, ControlEvent& outEvent) noexcept;
    static bool decodeExtendedDownNote(int note, int vel, ControlEvent& outEvent) noexcept;

    double intervalsPerRev_ { 256.0 };
    std::array<double, 2> encoderPhase01_ { 0.0, 0.0 };
    int lastDeck2EncodedLsb_ { -1 };

    // 14-bit MSB/LSB caches for decoding
    uint8_t decXfaderMsb_ { 64 };
    uint8_t decDeck2PhaseMsb_ { 0 };
    std::array<uint8_t, 2> decPitchMsb_ { 64, 64 };
    std::array<uint8_t, 2> decPitchLsb_ { 0, 0 };
};

} // namespace miniscratch
