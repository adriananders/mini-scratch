// SPDX-License-Identifier: GPL-3.0-or-later
#include "CanonicalMidiCodec.h"

#include <algorithm>
#include <cmath>

namespace miniscratch
{

namespace
{
[[nodiscard]] int encodeBipolar14Bit(float norm) noexcept
{
    norm = std::clamp(norm, -1.0f, 1.0f);
    const double scaled = (norm <= 0.0f) ? (8192.0 + static_cast<double>(norm) * 8192.0)
                                         : (8192.0 + static_cast<double>(norm) * 8191.0);
    return std::clamp(static_cast<int>(std::lround(scaled)), 0, 16383);
}

[[nodiscard]] int encodeBipolar7Bit(float norm) noexcept
{
    norm = std::clamp(norm, -1.0f, 1.0f);
    const double scaled = (norm <= 0.0f) ? (64.0 + static_cast<double>(norm) * 64.0)
                                         : (64.0 + static_cast<double>(norm) * 63.0);
    return std::clamp(static_cast<int>(std::lround(scaled)), 0, 127);
}

[[nodiscard]] float decodeBipolar14Bit(int val14) noexcept
{
    if (val14 <= 8192)
        return std::clamp(static_cast<float>(val14 - 8192) / 8192.0f, -1.0f, 0.0f);
    return std::clamp(static_cast<float>(val14 - 8192) / 8191.0f, 0.0f, 1.0f);
}

[[nodiscard]] float decodeBipolar7Bit(int val7) noexcept
{
    if (val7 <= 64)
        return std::clamp(static_cast<float>(val7 - 64) / 64.0f, -1.0f, 0.0f);
    return std::clamp(static_cast<float>(val7 - 64) / 63.0f, 0.0f, 1.0f);
}
[[nodiscard]] int encodeCutInLag7Bit(float lag) noexcept
{
    constexpr float kMinLag = 0.005f;
    constexpr float kMaxLag = 0.50f;
    constexpr float kSkew = 0.55f;
    const float prop = std::clamp((lag - kMinLag) / (kMaxLag - kMinLag), 0.0f, 1.0f);
    const float norm = std::pow(prop, kSkew);
    return std::clamp(static_cast<int>(std::lround(norm * 127.0f)), 0, 127);
}

[[nodiscard]] float decodeCutInLag7Bit(int val7) noexcept
{
    constexpr float kMinLag = 0.005f;
    constexpr float kMaxLag = 0.50f;
    constexpr float kInvSkew = 1.0f / 0.55f;
    const float norm = std::clamp(static_cast<float>(val7) / 127.0f, 0.0f, 1.0f);
    return kMinLag + (kMaxLag - kMinLag) * std::pow(norm, kInvSkew);
}
struct SimpleNoteMapping
{
    int note;
    uint8_t deck;
    ControlId id;
};

constexpr std::array<SimpleNoteMapping, 16> kSimpleExtendedNotes {{
    { CanonicalMidiCodec::kNoteDeck1Pfl,        0u,    ControlId::PflCueToggle },
    { CanonicalMidiCodec::kNoteDeck2Pfl,        1u,    ControlId::PflCueToggle },
    { CanonicalMidiCodec::kNoteHamsterToggle,   0xFFu, ControlId::HamsterToggle },
    { CanonicalMidiCodec::kNoteMixModeToggle,   0xFFu, ControlId::DualCutToggle },
    { CanonicalMidiCodec::kNoteFlipModeToggle,  0xFFu, ControlId::FlipModeToggle },
    { CanonicalMidiCodec::kNoteFadeFxCycle,     0xFFu, ControlId::FadeFxCyclePreset },
    { CanonicalMidiCodec::kNoteDeck1FilterMode, 0u,    ControlId::FilterModeToggle },
    { CanonicalMidiCodec::kNoteDeck2FilterMode, 1u,    ControlId::FilterModeToggle },
    { CanonicalMidiCodec::kNoteBrowsePush,      0xFFu, ControlId::BrowsePush },
    { CanonicalMidiCodec::kNoteDeck1Stutter,    0u,    ControlId::StutterPlay },
    { CanonicalMidiCodec::kNoteDeck2Stutter,    1u,    ControlId::StutterPlay },
    { CanonicalMidiCodec::kNoteDeck1PitchRange, 0u,    ControlId::PitchRangeCycle },
    { CanonicalMidiCodec::kNoteDeck2PitchRange, 1u,    ControlId::PitchRangeCycle },
    { CanonicalMidiCodec::kNoteDeck1JogReverse, 0u,    ControlId::JogReverseToggle },
    { CanonicalMidiCodec::kNoteDeck2JogReverse, 1u,    ControlId::JogReverseToggle },
    { CanonicalMidiCodec::kNoteRecordWav,       0xFFu, ControlId::RecordWavToggle },
}};
} // namespace

void CanonicalMidiCodec::reset() noexcept
{
    encoderPhase01_ = { 0.0, 0.0 };
    lastDeck2EncodedLsb_ = -1;
    decXfaderMsb_ = 64;
    decDeck2PhaseMsb_ = 0;
    decPitchMsb_ = { 64, 64 };
    decPitchLsb_ = { 0, 0 };
}

void CanonicalMidiCodec::setIntervalsPerRev(double intervalsPerRev) noexcept
{
    intervalsPerRev_ = std::max(16.0, intervalsPerRev);
}

void CanonicalMidiCodec::emitPhase14(int deck,
                                     int val14,
                                     juce::MidiBuffer& outMidi,
                                     int samplePos) noexcept
{
    if (deck == 0)
    {
        outMidi.addEvent(juce::MidiMessage::pitchWheel(kCanonicalChannel, val14), samplePos);
    }
    else
    {
        // Guarantee LSB (CC 34) changes on every tick so DAW hosts with VST3 CC deduplication
        // (e.g. Ableton Live) never drop consecutive multi-tick Deck 2 platter updates.
        int adjusted = std::clamp(val14, 0, 16383);
        if ((adjusted & 0x7F) == lastDeck2EncodedLsb_)
            adjusted ^= 1;
        lastDeck2EncodedLsb_ = adjusted & 0x7F;
        outMidi.addEvent(juce::MidiMessage::controllerEvent(kCanonicalChannel, kCcDeck2PhaseMsb, (adjusted >> 7) & 0x7F),
                         samplePos);
        outMidi.addEvent(juce::MidiMessage::controllerEvent(kCanonicalChannel, kCcDeck2PhaseLsb, adjusted & 0x7F),
                         samplePos);
    }
}

void CanonicalMidiCodec::encodeContinuousEvent(const ControlEvent& evt,
                                               int deck,
                                               juce::MidiBuffer& outMidi,
                                               int samplePos) noexcept
{
    switch (evt.id)
    {
        case ControlId::JogTouch:
        {
            const int cc = (deck == 0) ? kCcDeck1Touch : kCcDeck2Touch;
            outMidi.addEvent(juce::MidiMessage::controllerEvent(kCanonicalChannel, cc, evt.intValue != 0 ? 127 : 0),
                             samplePos);
            break;
        }
        case ControlId::JogDeltaTicks:
        case ControlId::JogNudgeRim:
        {
            double& ph = encoderPhase01_[static_cast<size_t>(deck)];
            ph += static_cast<double>(evt.intValue) / intervalsPerRev_;
            ph = ph - std::floor(ph);
            emitPhase14(deck, std::clamp(static_cast<int>(std::lround(ph * 16383.0)), 0, 16383), outMidi, samplePos);
            break;
        }
        case ControlId::JogAbsPhase14:
            emitPhase14(deck, std::clamp(evt.intValue, 0, 16383), outMidi, samplePos);
            break;
        case ControlId::CrossfaderPos:
        {
            const int val14 = std::clamp(static_cast<int>(std::lround(evt.floatValue * 16383.0f)), 0, 16383);
            outMidi.addEvent(juce::MidiMessage::controllerEvent(kCanonicalChannel, kCcCrossfaderMsb, (val14 >> 7) & 0x7F),
                             samplePos);
            outMidi.addEvent(juce::MidiMessage::controllerEvent(kCanonicalChannel, kCcCrossfaderLsb, val14 & 0x7F),
                             samplePos);
            break;
        }
        case ControlId::PitchFader:
        {
            const int val14 = encodeBipolar14Bit(evt.floatValue);
            outMidi.addEvent(juce::MidiMessage::controllerEvent(kCanonicalChannel,
                                                                deck == 0 ? kCcDeck1Pitch : kCcDeck2Pitch,
                                                                (val14 >> 7) & 0x7F),
                             samplePos);
            outMidi.addEvent(juce::MidiMessage::controllerEvent(kCanonicalChannel,
                                                                deck == 0 ? kCcDeck1PitchLsb : kCcDeck2PitchLsb,
                                                                val14 & 0x7F),
                             samplePos);
            break;
        }
        case ControlId::FilterOrLowEq:
            outMidi.addEvent(juce::MidiMessage::controllerEvent(kCanonicalChannel,
                                                                deck == 0 ? kCcDeck1Filter : kCcDeck2Filter,
                                                                encodeBipolar7Bit(evt.floatValue)),
                             samplePos);
            break;
        case ControlId::ChannelLevel:
        {
            const int val7 = std::clamp(static_cast<int>(std::lround(evt.floatValue * 127.0f)), 0, 127);
            outMidi.addEvent(juce::MidiMessage::controllerEvent(kCanonicalChannel,
                                                                deck == 0 ? kCcDeck1Level : kCcDeck2Level,
                                                                val7),
                             samplePos);
            break;
        }
        default:
            encodeMixerCcEvent(evt, deck, outMidi, samplePos);
            break;
    }
}

void CanonicalMidiCodec::encodeMixerCcEvent(const ControlEvent& evt,
                                            int deck,
                                            juce::MidiBuffer& outMidi,
                                            int samplePos) noexcept
{
    switch (evt.id)
    {
        case ControlId::MainLevel:
            outMidi.addEvent(juce::MidiMessage::controllerEvent(
                                 kCanonicalChannel, kCcMainLevel,
                                 std::clamp(static_cast<int>(std::lround(evt.floatValue * 127.0f)), 0, 127)),
                             samplePos);
            break;
        case ControlId::CueLevel:
            outMidi.addEvent(juce::MidiMessage::controllerEvent(
                                 kCanonicalChannel, kCcCueLevel,
                                 std::clamp(static_cast<int>(std::lround(evt.floatValue * 127.0f)), 0, 127)),
                             samplePos);
            break;
        case ControlId::CutInLag:
            outMidi.addEvent(juce::MidiMessage::controllerEvent(
                                 kCanonicalChannel, kCcCutInLag, encodeCutInLag7Bit(evt.floatValue)),
                             samplePos);
            break;
        case ControlId::PadModeSelect:
            outMidi.addEvent(juce::MidiMessage::controllerEvent(
                                 kCanonicalChannel, deck == 0 ? kCcDeck1PadMode : kCcDeck2PadMode,
                                 std::clamp(evt.intValue, 0, 4)),
                             samplePos);
            break;
        case ControlId::FadeFxToggle:
            outMidi.addEvent(juce::MidiMessage::controllerEvent(kCanonicalChannel, kCcFadeFxArmed, 127), samplePos);
            break;
        case ControlId::FadeFxDepth:
            outMidi.addEvent(juce::MidiMessage::controllerEvent(
                                 kCanonicalChannel, kCcFadeFxDepth,
                                 std::clamp(static_cast<int>(std::lround(evt.floatValue * 127.0f)), 0, 127)),
                             samplePos);
            break;
        case ControlId::GrooveAnchorSync:
            outMidi.addEvent(juce::MidiMessage::controllerEvent(
                                 kCanonicalChannel, kCcGrooveAnchor,
                                 std::clamp(static_cast<int>(std::lround(evt.floatValue * 127.0f)), 0, 127)),
                             samplePos);
            break;
        default:
            break;
    }
}

void CanonicalMidiCodec::encodeExtendedTriggerEvent(const ControlEvent& evt,
                                                    int deck,
                                                    juce::MidiBuffer& outMidi,
                                                    int samplePos) noexcept
{
    auto emitNote = [&](int note, uint8_t vel = 127u) noexcept {
        outMidi.addEvent(juce::MidiMessage::noteOn(kCanonicalChannel, note, vel), samplePos);
    };

    if (evt.id == ControlId::AutoLoopToggle || evt.id == ControlId::LoopBankShift)
    {
        emitNote((deck == 0 ? kNoteDeck1LoopBase : kNoteDeck2LoopBase) + std::clamp(evt.intValue, 0, 3),
                 evt.id == ControlId::LoopBankShift ? 64u : 127u);
        return;
    }
    if (evt.id == ControlId::LoadTrack)
    {
        emitNote(deck == 0 ? kNoteDeck1Load : kNoteDeck2Load, evt.intValue == 2 ? 64u : 127u);
        return;
    }
    if (evt.id == ControlId::BrowseDelta)
    {
        emitNote(kNoteBrowseDelta, static_cast<uint8_t>(std::clamp(64 + evt.intValue, 1, 127)));
        return;
    }
    if (evt.id == ControlId::RandomSample)
    {
        emitNote(kNoteRandomSample);
        return;
    }

    const uint8_t targetDeck = (evt.deck == 0xFFu) ? 0xFFu : static_cast<uint8_t>(deck);
    for (const auto& entry : kSimpleExtendedNotes)
    {
        if (entry.id == evt.id && (entry.deck == 0xFFu || entry.deck == targetDeck))
        {
            emitNote(entry.note);
            return;
        }
    }
}

void CanonicalMidiCodec::encodeTriggerEvent(const ControlEvent& evt,
                                            int deck,
                                            juce::MidiBuffer& outMidi,
                                            int samplePos) noexcept
{
    const bool pressed = (evt.flags & 0x01u) != 0;
    const bool shifted = (evt.flags & 0x02u) != 0;
    auto emitGate = [&](int note, bool on, uint8_t vel = 127u) noexcept {
        outMidi.addEvent(on ? juce::MidiMessage::noteOn(kCanonicalChannel, note, vel)
                            : juce::MidiMessage::noteOff(kCanonicalChannel, note),
                         samplePos);
    };

    switch (evt.id)
    {
        case ControlId::HotCueTrigger:
        case ControlId::HotCueSliceLoop:
        {
            const int base = (deck == 0) ? kNoteDeck1HotCueBase : kNoteDeck2HotCueBase;
            const int note = base + std::clamp(evt.intValue, 0, 3);
            emitGate(note, true, (evt.id == ControlId::HotCueSliceLoop) ? 64u : 127u);
            encoderPhase01_[static_cast<size_t>(deck)] = 0.0;
            if (deck == 0)
                outMidi.addEvent(juce::MidiMessage::pitchWheel(kCanonicalChannel, 0), samplePos);
            break;
        }
        case ControlId::PadFxGate:
        {
            const int base = (deck == 0) ? kNotePadFxBase : kNoteDeck2PadFxBase;
            emitGate(base + std::clamp(evt.intValue, 0, 3) + (shifted ? 4 : 0), pressed);
            break;
        }
        case ControlId::PitchSynthNote:
            emitGate(std::clamp(kNotePitchSynthBase + evt.intValue, 48, 71), pressed, 120u);
            break;
        case ControlId::PlayPause:
            emitGate(deck == 0 ? kNoteDeck1Play : kNoteDeck2Play, true);
            break;
        case ControlId::CueButton:
            emitGate(deck == 0 ? kNoteDeck1Cue : kNoteDeck2Cue, evt.intValue != 0);
            break;
        case ControlId::SyncButton:
            emitGate(deck == 0 ? kNoteDeck1Sync : kNoteDeck2Sync, true);
            break;
        case ControlId::StemMuteToggle:
            emitGate((deck == 0 ? kNoteDeck1StemBase : kNoteDeck2StemBase) + std::clamp(evt.intValue, 0, 3),
                     true, shifted ? 64u : 127u);
            break;
        case ControlId::AcapellaToggle:
            emitGate(deck == 0 ? kNoteDeck1Acapella : kNoteDeck2Acapella, true);
            break;
        case ControlId::InstrumentalToggle:
            emitGate(deck == 0 ? kNoteDeck1Inst : kNoteDeck2Inst, true);
            break;
        default:
            encodeExtendedTriggerEvent(evt, deck, outMidi, samplePos);
            break;
    }
}

void CanonicalMidiCodec::encodeEvent(const ControlEvent& evt,
                                     juce::MidiBuffer& outMidi,
                                     int samplePos) noexcept
{
    const int deck = (evt.deck == 0) ? 0 : 1;
    switch (evt.id)
    {
        case ControlId::JogTouch:
        case ControlId::JogDeltaTicks:
        case ControlId::JogNudgeRim:
        case ControlId::JogAbsPhase14:
        case ControlId::CrossfaderPos:
        case ControlId::PitchFader:
        case ControlId::FilterOrLowEq:
        case ControlId::ChannelLevel:
        case ControlId::MainLevel:
        case ControlId::CueLevel:
        case ControlId::CutInLag:
        case ControlId::PadModeSelect:
        case ControlId::FadeFxToggle:
        case ControlId::FadeFxDepth:
        case ControlId::GrooveAnchorSync:
            encodeContinuousEvent(evt, deck, outMidi, samplePos);
            break;
        default:
            encodeTriggerEvent(evt, deck, outMidi, samplePos);
            break;
    }
}

bool CanonicalMidiCodec::decodeExtendedController(int cc, int val, ControlEvent& outEvent) noexcept
{
    switch (cc)
    {
        case kCcMainLevel:
            outEvent.deck = 0xFFu;
            outEvent.id = ControlId::MainLevel;
            outEvent.floatValue = static_cast<float>(val) / 127.0f;
            return true;
        case kCcCueLevel:
            outEvent.deck = 0xFFu;
            outEvent.id = ControlId::CueLevel;
            outEvent.floatValue = static_cast<float>(val) / 127.0f;
            return true;
        case kCcCutInLag:
            outEvent.deck = 0xFFu;
            outEvent.id = ControlId::CutInLag;
            outEvent.floatValue = decodeCutInLag7Bit(val);
            return true;
        case kCcDeck1PadMode:
        case kCcDeck2PadMode:
            outEvent.deck = (cc == kCcDeck1PadMode) ? 0u : 1u;
            outEvent.id = ControlId::PadModeSelect;
            outEvent.intValue = std::clamp(val, 0, 4);
            return true;
        case kCcFadeFxDepth:
            outEvent.deck = 0xFFu;
            outEvent.id = ControlId::FadeFxDepth;
            outEvent.floatValue = static_cast<float>(val) / 127.0f;
            return true;
        case kCcFadeFxArmed:
            outEvent.deck = 0xFFu;
            outEvent.id = ControlId::FadeFxToggle;
            outEvent.intValue = (val >= 64) ? 1 : 0;
            return true;
        case kCcGrooveAnchor:
            outEvent.deck = 0;
            outEvent.id = ControlId::GrooveAnchorSync;
            outEvent.floatValue = static_cast<float>(val) / 127.0f;
            return true;
        default:
            return false;
    }
}

bool CanonicalMidiCodec::decodeCanonicalController(int cc, int val, ControlEvent& outEvent) noexcept
{
    switch (cc)
    {
        case kCcCrossfaderMsb:
            decXfaderMsb_ = static_cast<uint8_t>(val);
            outEvent.deck = 0xFFu;
            outEvent.id = ControlId::CrossfaderPos;
            outEvent.floatValue = static_cast<float>(val) / 127.0f;
            return true;
        case kCcCrossfaderLsb:
            outEvent.deck = 0xFFu;
            outEvent.id = ControlId::CrossfaderPos;
            outEvent.floatValue = static_cast<float>((static_cast<int>(decXfaderMsb_) << 7) | val) / 16383.0f;
            return true;
        case kCcDeck2PhaseMsb:
            // Cache MSB without emitting a half-updated LSB=0 jump; LSB (CC 34) immediately commits the 14-bit phase!
            decDeck2PhaseMsb_ = static_cast<uint8_t>(val);
            return false;
        case kCcDeck2PhaseLsb:
            outEvent.deck = 1;
            outEvent.id = ControlId::JogAbsPhase14;
            outEvent.intValue = (static_cast<int>(decDeck2PhaseMsb_) << 7) | val;
            return true;
        case kCcDeck1Touch:
        case kCcDeck2Touch:
            outEvent.deck = (cc == kCcDeck1Touch) ? 0u : 1u;
            outEvent.id = ControlId::JogTouch;
            outEvent.intValue = (val >= 64) ? 1 : 0;
            return true;
        case kCcDeck1Pitch:
        case kCcDeck2Pitch:
        {
            const uint8_t d = (cc == kCcDeck1Pitch) ? 0u : 1u;
            decPitchMsb_[d] = static_cast<uint8_t>(val);
            outEvent.deck = d;
            outEvent.id = ControlId::PitchFader;
            outEvent.floatValue = decodeBipolar14Bit((val << 7) | static_cast<int>(decPitchLsb_[d]));
            return true;
        }
        case kCcDeck1PitchLsb:
        case kCcDeck2PitchLsb:
        {
            const uint8_t d = (cc == kCcDeck1PitchLsb) ? 0u : 1u;
            decPitchLsb_[d] = static_cast<uint8_t>(val);
            outEvent.deck = d;
            outEvent.id = ControlId::PitchFader;
            outEvent.floatValue = decodeBipolar14Bit((static_cast<int>(decPitchMsb_[d]) << 7) | val);
            return true;
        }
        case kCcDeck1Filter:
        case kCcDeck2Filter:
            outEvent.deck = (cc == kCcDeck1Filter) ? 0u : 1u;
            outEvent.id = ControlId::FilterOrLowEq;
            outEvent.floatValue = decodeBipolar7Bit(val);
            return true;
        case kCcDeck1Level:
        case kCcDeck2Level:
            outEvent.deck = (cc == kCcDeck1Level) ? 0u : 1u;
            outEvent.id = ControlId::ChannelLevel;
            outEvent.floatValue = static_cast<float>(val) / 127.0f;
            return true;
        default:
            return decodeExtendedController(cc, val, outEvent);
    }
}

bool CanonicalMidiCodec::decodeExtendedDownNote(int note, int vel, ControlEvent& outEvent) noexcept
{
    if (note >= kNoteDeck2StemBase && note < kNoteDeck2StemBase + 4)
    {
        outEvent.deck = 1;
        outEvent.id = ControlId::StemMuteToggle;
        outEvent.intValue = note - kNoteDeck2StemBase;
        outEvent.flags = (vel <= 64) ? 0x02u : 0x00u;
        return true;
    }
    if (note >= kNoteDeck1LoopBase && note < kNoteDeck1LoopBase + 8)
    {
        const bool isDeck2 = (note >= kNoteDeck2LoopBase);
        outEvent.deck = isDeck2 ? 1u : 0u;
        outEvent.id = (vel <= 64) ? ControlId::LoopBankShift : ControlId::AutoLoopToggle;
        outEvent.intValue = note - (isDeck2 ? kNoteDeck2LoopBase : kNoteDeck1LoopBase);
        return true;
    }
    if (note == kNoteDeck1Load || note == kNoteDeck2Load)
    {
        outEvent.deck = (note == kNoteDeck1Load) ? 0u : 1u;
        outEvent.id = ControlId::LoadTrack;
        outEvent.intValue = (vel <= 64) ? 2 : 1;
        return true;
    }
    if (note == kNoteBrowseDelta)
    {
        outEvent.deck = 0xFFu;
        outEvent.id = ControlId::BrowseDelta;
        outEvent.intValue = vel - 64;
        return true;
    }
    if (note == kNoteRandomSample)
    {
        outEvent.deck = 0xFFu;
        outEvent.id = ControlId::RandomSample;
        outEvent.intValue = 1;
        return true;
    }

    for (const auto& entry : kSimpleExtendedNotes)
    {
        if (entry.note == note)
        {
            outEvent.deck = entry.deck;
            outEvent.id = entry.id;
            outEvent.intValue = 1;
            return true;
        }
    }
    return false;
}

bool CanonicalMidiCodec::decodeCanonicalDownNote(int note, int vel, ControlEvent& outEvent) noexcept
{
    if (note >= kNoteDeck1HotCueBase && note < kNoteDeck1HotCueBase + 4)
    {
        outEvent.deck = 0;
        outEvent.id = (vel <= 64) ? ControlId::HotCueSliceLoop : ControlId::HotCueTrigger;
        outEvent.intValue = note - kNoteDeck1HotCueBase;
        return true;
    }
    if (note >= kNoteDeck2HotCueBase && note < kNoteDeck2HotCueBase + 4)
    {
        outEvent.deck = 1;
        outEvent.id = (vel <= 64) ? ControlId::HotCueSliceLoop : ControlId::HotCueTrigger;
        outEvent.intValue = note - kNoteDeck2HotCueBase;
        return true;
    }
    if (note == kNoteDeck1Play || note == kNoteDeck2Play)
    {
        outEvent.deck = (note == kNoteDeck1Play) ? 0u : 1u;
        outEvent.id = ControlId::PlayPause;
        outEvent.intValue = 1;
        return true;
    }
    if (note == kNoteDeck1Sync || note == kNoteDeck2Sync)
    {
        outEvent.deck = (note == kNoteDeck1Sync) ? 0u : 1u;
        outEvent.id = ControlId::SyncButton;
        outEvent.intValue = 1;
        return true;
    }
    if (note >= kNoteDeck1StemBase && note < kNoteDeck1StemBase + 4)
    {
        outEvent.deck = 0;
        outEvent.id = ControlId::StemMuteToggle;
        outEvent.intValue = note - kNoteDeck1StemBase;
        outEvent.flags = (vel <= 64) ? 0x02u : 0x00u;
        return true;
    }
    if (note == kNoteDeck1Acapella || note == kNoteDeck2Acapella)
    {
        outEvent.deck = (note == kNoteDeck1Acapella) ? 0u : 1u;
        outEvent.id = ControlId::AcapellaToggle;
        outEvent.intValue = 1;
        return true;
    }
    if (note == kNoteDeck1Inst || note == kNoteDeck2Inst)
    {
        outEvent.deck = (note == kNoteDeck1Inst) ? 0u : 1u;
        outEvent.id = ControlId::InstrumentalToggle;
        outEvent.intValue = 1;
        return true;
    }
    return decodeExtendedDownNote(note, vel, outEvent);
}

bool CanonicalMidiCodec::decodeCanonicalNote(int note, int vel, bool down, ControlEvent& outEvent) noexcept
{
    // Pad FX / Transformer Gates (Deck 1: 24..31, Deck 2: 85..92)
    if ((note >= kNotePadFxBase && note < kNotePadFxBase + 8)
        || (note >= kNoteDeck2PadFxBase && note < kNoteDeck2PadFxBase + 8))
    {
        const bool isDeck2 = (note >= kNoteDeck2PadFxBase);
        const int offset = note - (isDeck2 ? kNoteDeck2PadFxBase : kNotePadFxBase);
        outEvent.deck = isDeck2 ? 1u : 0u;
        outEvent.id = ControlId::PadFxGate;
        outEvent.intValue = offset % 4;
        outEvent.flags = static_cast<uint8_t>((down ? 0x01u : 0x00u) | (offset >= 4 ? 0x02u : 0x00u));
        return true;
    }
    // Pitch Synth Chromatic Notes (C3..B4 = 48..71)
    if (note >= kNotePitchSynthBase && note <= 71)
    {
        outEvent.deck = 0;
        outEvent.id = ControlId::PitchSynthNote;
        outEvent.intValue = note - kNotePitchSynthBase;
        outEvent.flags = down ? 0x01u : 0x00u;
        return true;
    }
    // Cue Buttons (momentary)
    if (note == kNoteDeck1Cue || note == kNoteDeck2Cue)
    {
        outEvent.deck = (note == kNoteDeck1Cue) ? 0u : 1u;
        outEvent.id = ControlId::CueButton;
        outEvent.intValue = down ? 1 : 0;
        return true;
    }
    return down ? decodeCanonicalDownNote(note, vel, outEvent) : false;
}

bool CanonicalMidiCodec::decodeIncomingMidi(const juce::MidiMessage& msg,
                                            int samplePos,
                                            MixtrackGoMap& rawHardwareFallback,
                                            bool acceptCanonical,
                                            ControlEvent& outEvent) noexcept
{
    outEvent = {};
    outEvent.sampleOffset = samplePos;

    if (acceptCanonical && msg.getChannel() == kCanonicalChannel)
    {
        if (msg.isPitchWheel())
        {
            outEvent.deck = 0;
            outEvent.id = ControlId::JogAbsPhase14;
            outEvent.intValue = msg.getPitchWheelValue();
            return true;
        }
        if (msg.isController())
        {
            const int cc = msg.getControllerNumber();
            if (cc == kCcDeck2PhaseMsb)
            {
                decDeck2PhaseMsb_ = static_cast<uint8_t>(msg.getControllerValue());
                return false; // Consumed (do not fall back to raw MixtrackGoMap!)
            }
            if (decodeCanonicalController(cc, msg.getControllerValue(), outEvent))
                return true;
        }
        if (msg.isNoteOn() || msg.isNoteOff())
        {
            const bool down = msg.isNoteOn() && msg.getVelocity() > 0;
            if (decodeCanonicalNote(msg.getNoteNumber(), msg.getVelocity(), down, outEvent))
                return true;
        }
    }

    // Fallback: Raw multi-channel Numark Mixtrack Go MIDI (e.g., Logic/Reaper/MPE/Standalone direct)
    return rawHardwareFallback.translateHardwareMidi(msg, samplePos, outEvent);
}

} // namespace miniscratch
