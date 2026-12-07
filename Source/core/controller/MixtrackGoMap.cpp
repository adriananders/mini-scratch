// SPDX-License-Identifier: GPL-3.0-or-later
#include "MixtrackGoMap.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace miniscratch
{

namespace
{
[[nodiscard]] uint64_t steadyMillis() noexcept
{
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
}

[[nodiscard]] int decodeTwosComplement7Bit(int value) noexcept
{
    return (value >= 64) ? (value - 128) : value;
}

// Exact center-detent decoders: 64 (7-bit) and 8192 (14-bit) map to exact 0.0f!
[[nodiscard]] float decodeBipolar7Bit(int value) noexcept
{
    if (value <= 64)
        return std::clamp(static_cast<float>(value - 64) / 64.0f, -1.0f, 0.0f);
    return std::clamp(static_cast<float>(value - 64) / 63.0f, 0.0f, 1.0f);
}

[[nodiscard]] float decodeBipolar14Bit(int val14) noexcept
{
    if (val14 <= 8192)
        return std::clamp(static_cast<float>(val14 - 8192) / 8192.0f, -1.0f, 0.0f);
    return std::clamp(static_cast<float>(val14 - 8192) / 8191.0f, 0.0f, 1.0f);
}
} // namespace

std::vector<juce::MidiMessage> MixtrackGoMap::buildInitHandshakeMessages()
{
    std::vector<juce::MidiMessage> msgs;
    // 1. Universal MIDI Device Identity Inquiry (broadcast ID 0x7F + device ID 0x00):
    //    Verified live on MixTrack Go (PID 0x005B): exits Demo Attract Lightshow cleanly!
    const uint8_t exitDemoBroadcast[] = { 0x7E, 0x7F, 0x06, 0x01 };
    msgs.push_back(juce::MidiMessage::createSysExMessage(exitDemoBroadcast, static_cast<int>(sizeof(exitDemoBroadcast))));
    const uint8_t exitDemo[] = { 0x7E, 0x00, 0x06, 0x01 };
    msgs.push_back(juce::MidiMessage::createSysExMessage(exitDemo, static_cast<int>(sizeof(exitDemo))));

    // 2. Serato / inMusic Host-Control Enable: F0 00 20 7F 03 F7
    const uint8_t seratoEnable[] = { 0x00, 0x20, 0x7F, 0x03 };
    msgs.push_back(juce::MidiMessage::createSysExMessage(seratoEnable, static_cast<int>(sizeof(seratoEnable))));

    // 3. Serato / inMusic Status-Dump Request: F0 00 20 7F 03 01 F7
    //    Verified live: causes MixTrack Go to dump Filter, Level, 14-bit Pitch, Crossfader, Main, Cue Level!
    const uint8_t seratoDump[] = { 0x00, 0x20, 0x7F, 0x03, 0x01 };
    msgs.push_back(juce::MidiMessage::createSysExMessage(seratoDump, static_cast<int>(sizeof(seratoDump))));

    return msgs;
}

std::vector<juce::MidiMessage> MixtrackGoMap::buildShutdownMessages()
{
    std::vector<juce::MidiMessage> msgs;
    // Turn all MixTrack Go LEDs off cleanly (0x9E 0x7F 0x00) before shutdown SysEx
    msgs.push_back(juce::MidiMessage::noteOn(15, 0x7F, static_cast<uint8_t>(0x00)));
    const uint8_t shutdownMsg[] = { 0x00, 0x20, 0x7F, 0x02 };
    msgs.push_back(juce::MidiMessage::createSysExMessage(shutdownMsg, static_cast<int>(sizeof(shutdownMsg))));
    return msgs;
}

bool MixtrackGoMap::loadProfileJson(const juce::File& jsonFile)
{
    if (! jsonFile.existsAsFile())
        return false;

    const auto parsed = juce::JSON::parse(jsonFile.loadFileAsString());
    const auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return false;

    auto readByte = [&](const char* k, uint8_t& dst) {
        if (obj->hasProperty(k))
            dst = static_cast<uint8_t>(std::clamp(static_cast<int>(obj->getProperty(k)), 0, 127));
    };

    if (obj->hasProperty("deviceNameMatch"))
        profile_.deviceNameMatch = obj->getProperty("deviceNameMatch").toString();
    if (obj->hasProperty("usbVendorId"))
        profile_.usbVendorId = static_cast<uint16_t>(static_cast<int>(obj->getProperty("usbVendorId")));
    if (obj->hasProperty("usbProductId"))
        profile_.usbProductId = static_cast<uint16_t>(static_cast<int>(obj->getProperty("usbProductId")));
    if (obj->hasProperty("intervalsPerRev"))
        profile_.intervalsPerRev = static_cast<double>(obj->getProperty("intervalsPerRev"));

    readByte("deck1Chan", profile_.deck1Chan);
    readByte("deck2Chan", profile_.deck2Chan);
    readByte("padDeck1Chan", profile_.padDeck1Chan);
    readByte("padDeck2Chan", profile_.padDeck2Chan);
    readByte("mixerChan", profile_.mixerChan);
    readByte("notePlay", profile_.notePlay);
    readByte("noteCue", profile_.noteCue);
    readByte("noteSync", profile_.noteSync);
    readByte("noteJogTouch", profile_.noteJogTouch);
    readByte("noteShift", profile_.noteShift);
    readByte("notePfl", profile_.notePfl);
    readByte("notePflShift", profile_.notePflShift);
    readByte("noteAcapella", profile_.noteAcapella);
    readByte("noteInstrumental", profile_.noteInstrumental);
    readByte("notePadModeShift", profile_.notePadModeShift);
    readByte("padBaseNote", profile_.padBaseNote);
    readByte("padShiftBaseNote", profile_.padShiftBaseNote);
    readByte("ccJogWheel", profile_.ccJogWheel);
    readByte("ccPitchMsb", profile_.ccPitchMsb);
    readByte("ccPitchLsb", profile_.ccPitchLsb);
    readByte("ccFilter", profile_.ccFilter);
    readByte("ccChannelLevel", profile_.ccChannelLevel);
    readByte("ccCrossfaderMsb", profile_.ccCrossfaderMsb);
    readByte("ccCrossfaderLsb", profile_.ccCrossfaderLsb);
    readByte("ccMainLevel", profile_.ccMainLevel);
    readByte("ccCueLevel", profile_.ccCueLevel);
    readByte("ccBrowseEncoder", profile_.ccBrowseEncoder);
    readByte("noteBrowsePush", profile_.noteBrowsePush);
    readByte("noteLoad1", profile_.noteLoad1);
    readByte("noteLoad2", profile_.noteLoad2);
    readByte("noteFadeFx", profile_.noteFadeFx);
    return true;
}

bool MixtrackGoMap::saveProfileJson(const juce::File& jsonFile) const
{
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("deviceNameMatch", profile_.deviceNameMatch);
    obj->setProperty("usbVendorId", static_cast<int>(profile_.usbVendorId));
    obj->setProperty("usbProductId", static_cast<int>(profile_.usbProductId));
    obj->setProperty("intervalsPerRev", profile_.intervalsPerRev);
    obj->setProperty("deck1Chan", static_cast<int>(profile_.deck1Chan));
    obj->setProperty("deck2Chan", static_cast<int>(profile_.deck2Chan));
    obj->setProperty("padDeck1Chan", static_cast<int>(profile_.padDeck1Chan));
    obj->setProperty("padDeck2Chan", static_cast<int>(profile_.padDeck2Chan));
    obj->setProperty("mixerChan", static_cast<int>(profile_.mixerChan));
    obj->setProperty("notePlay", static_cast<int>(profile_.notePlay));
    obj->setProperty("noteCue", static_cast<int>(profile_.noteCue));
    obj->setProperty("noteSync", static_cast<int>(profile_.noteSync));
    obj->setProperty("noteJogTouch", static_cast<int>(profile_.noteJogTouch));
    obj->setProperty("noteShift", static_cast<int>(profile_.noteShift));
    obj->setProperty("notePfl", static_cast<int>(profile_.notePfl));
    obj->setProperty("notePflShift", static_cast<int>(profile_.notePflShift));
    obj->setProperty("noteAcapella", static_cast<int>(profile_.noteAcapella));
    obj->setProperty("noteInstrumental", static_cast<int>(profile_.noteInstrumental));
    obj->setProperty("notePadModeShift", static_cast<int>(profile_.notePadModeShift));
    obj->setProperty("padBaseNote", static_cast<int>(profile_.padBaseNote));
    obj->setProperty("padShiftBaseNote", static_cast<int>(profile_.padShiftBaseNote));
    obj->setProperty("ccJogWheel", static_cast<int>(profile_.ccJogWheel));
    obj->setProperty("ccPitchMsb", static_cast<int>(profile_.ccPitchMsb));
    obj->setProperty("ccPitchLsb", static_cast<int>(profile_.ccPitchLsb));
    obj->setProperty("ccFilter", static_cast<int>(profile_.ccFilter));
    obj->setProperty("ccChannelLevel", static_cast<int>(profile_.ccChannelLevel));
    obj->setProperty("ccCrossfaderMsb", static_cast<int>(profile_.ccCrossfaderMsb));
    obj->setProperty("ccCrossfaderLsb", static_cast<int>(profile_.ccCrossfaderLsb));
    obj->setProperty("ccMainLevel", static_cast<int>(profile_.ccMainLevel));
    obj->setProperty("ccCueLevel", static_cast<int>(profile_.ccCueLevel));
    obj->setProperty("ccBrowseEncoder", static_cast<int>(profile_.ccBrowseEncoder));
    obj->setProperty("noteBrowsePush", static_cast<int>(profile_.noteBrowsePush));
    obj->setProperty("noteLoad1", static_cast<int>(profile_.noteLoad1));
    obj->setProperty("noteLoad2", static_cast<int>(profile_.noteLoad2));
    obj->setProperty("noteFadeFx", static_cast<int>(profile_.noteFadeFx));
    return jsonFile.replaceWithText(juce::JSON::toString(juce::var(obj.release()), false));
}

void MixtrackGoMap::markShiftUsed() noexcept
{
    if (shiftHeld_[0]) shiftUsedAsModifier_[0] = true;
    if (shiftHeld_[1]) shiftUsedAsModifier_[1] = true;
}

bool MixtrackGoMap::translateDeckButtonDown(uint8_t deck,
                                            int note,
                                            bool sh,
                                            ControlEvent& outEvent) noexcept
{
    if (note == profile_.notePlay)
    {
        if (sh) markShiftUsed();
        outEvent.id = sh ? ControlId::StutterPlay : ControlId::PlayPause;
        outEvent.intValue = 1;
        return true;
    }
    if (note == profile_.noteSync)
    {
        if (sh) markShiftUsed();
        outEvent.id = sh ? ControlId::PitchRangeCycle : ControlId::SyncButton;
        outEvent.intValue = 1;
        return true;
    }
    if (note == profile_.notePflShift || (note == profile_.notePfl && sh))
    {
        markShiftUsed();
        // Live verified: MixTrack Go hardware remaps Shift + Left/Right Headphone to 90 54 / 91 54!
        // Left Headphone (Deck 1) toggles Hamster; Right Headphone (Deck 2) toggles Mix Mode.
        outEvent.id = (deck == 0) ? ControlId::HamsterToggle : ControlId::DualCutToggle;
        outEvent.intValue = 1;
        return true;
    }
    if (note == profile_.notePfl)
    {
        outEvent.id = ControlId::PflCueToggle;
        outEvent.intValue = 1;
        return true;
    }
    if (note == profile_.noteAcapella)
    {
        if (sh) markShiftUsed();
        outEvent.id = sh ? ControlId::HamsterToggle : ControlId::AcapellaToggle;
        outEvent.intValue = 1;
        return true;
    }
    if (note == profile_.noteInstrumental)
    {
        if (sh) markShiftUsed();
        outEvent.id = sh ? ControlId::JogReverseToggle : ControlId::InstrumentalToggle;
        outEvent.intValue = 1;
        return true;
    }
    return false;
}

bool MixtrackGoMap::translateDeckNote(uint8_t deck,
                                      int note,
                                      bool down,
                                      bool anyShift,
                                      ControlEvent& outEvent) noexcept
{
    const bool sh = shiftHeld_[deck] || anyShift;
    outEvent.deck = deck;
    outEvent.flags = static_cast<uint8_t>((down ? 0x01u : 0x00u) | (sh ? 0x02u : 0x00u));

    if (note == profile_.noteShift)
    {
        shiftHeld_[deck] = down;
        if (down)
            shiftUsedAsModifier_[deck] = false;
        return false;
    }
    // Capacitive Platter Touch (verified live: 90 50 7F / 80 50 00, plus 0x06 compat fallback)
    if (note == profile_.noteJogTouch || note == 0x06)
    {
        jogTouched_[deck] = down;
        outEvent.id = ControlId::JogTouch;
        outEvent.intValue = down ? 1 : 0;
        return true;
    }
    if (note == profile_.noteCue)
    {
        if (sh && down)
        {
            markShiftUsed();
            outEvent.id = (deck == 1) ? ControlId::RecordWavToggle : ControlId::GrooveAnchorSync;
            outEvent.floatValue = 0.0f;
            outEvent.intValue = 1;
            return true;
        }
        outEvent.id = ControlId::CueButton;
        outEvent.intValue = down ? 1 : 0;
        return true;
    }
    return down ? translateDeckButtonDown(deck, note, sh, outEvent) : false;
}

bool MixtrackGoMap::translatePadTrigger(uint8_t deck,
                                        int padIdx,
                                        bool down,
                                        bool sh,
                                        ControlEvent& outEvent) noexcept
{
    outEvent.flags = static_cast<uint8_t>((down ? 0x01u : 0x00u) | (sh ? 0x02u : 0x00u));

    switch (activePadBank_[deck])
    {
        case PadBank::HotCues:
            if (! down) return false;
            outEvent.id = sh ? ControlId::HotCueSliceLoop : ControlId::HotCueTrigger;
            outEvent.intValue = padIdx;
            return true;

        case PadBank::LoopsGo:
            if (! down) return false;
            outEvent.id = sh ? ControlId::LoopBankShift : ControlId::AutoLoopToggle;
            outEvent.intValue = padIdx;
            return true;

        case PadBank::PadFxGo:
            // Momentary press + release for Transformer Gate, Dub Echo, Vinyl Brake, Slip-Reverse!
            outEvent.id = ControlId::PadFxGate;
            outEvent.intValue = padIdx;
            return true;

        case PadBank::PitchSynth:
        {
            static constexpr std::array<int, 4> kDefaultSynthSemis { 0, 3, 5, 7 };
            outEvent.id = ControlId::PitchSynthNote;
            outEvent.intValue = kDefaultSynthSemis[static_cast<size_t>(padIdx)] + (sh ? 12 : 0);
            return true;
        }

        case PadBank::Stems:
            if (! down) return false;
            outEvent.id = ControlId::StemMuteToggle;
            outEvent.intValue = padIdx;
            return true;
    }
    return false;
}

bool MixtrackGoMap::translatePadChannelNote(uint8_t deck,
                                            int note,
                                            bool down,
                                            bool anyShift,
                                            ControlEvent& outEvent) noexcept
{
    outEvent.deck = deck;

    // Live-verified Dual-Purpose MODE / SHIFT button (94 00 / 95 00):
    // - Hold while pressing any other control -> triggers that control's Shift Layer!
    // - Quick tap & release without pressing anything else -> cycles the 4 hardware Pad Modes!
    if (note == profile_.notePadModeShift)
    {
        if (down)
        {
            shiftHeld_[deck] = true;
            shiftUsedAsModifier_[deck] = false;
            return false;
        }

        const bool wasUsedAsShift = shiftUsedAsModifier_[deck];
        shiftHeld_[deck] = false;
        shiftUsedAsModifier_[deck] = false;
        if (! wasUsedAsShift)
        {
            PadBank nextBank = PadBank::HotCues;
            switch (activePadBank_[deck])
            {
                case PadBank::HotCues:    nextBank = PadBank::LoopsGo; break;
                case PadBank::LoopsGo:    nextBank = PadBank::PadFxGo; break;
                case PadBank::PadFxGo:    nextBank = PadBank::Stems; break;
                case PadBank::PitchSynth: nextBank = PadBank::Stems; break;
                case PadBank::Stems:      nextBank = PadBank::HotCues; break;
            }
            activePadBank_[deck] = nextBank;
            outEvent.id = ControlId::PadModeSelect;
            outEvent.intValue = static_cast<int32_t>(nextBank);
            return true;
        }
        return false;
    }

    // Live-verified 4 Performance Pads:
    // - Normal: 94 14..17 (Deck 1) and 95 14..17 (Deck 2)
    // - Hardware Shift + Pad: 94 1C..1F (Deck 1) and 95 1C..1F (Deck 2)!
    const bool isNormalPad = (note >= profile_.padBaseNote && note < profile_.padBaseNote + 4);
    const bool isShiftedPad = (note >= profile_.padShiftBaseNote && note < profile_.padShiftBaseNote + 4);
    if (! isNormalPad && ! isShiftedPad)
        return false;

    const int padIdx = isShiftedPad ? (note - profile_.padShiftBaseNote) : (note - profile_.padBaseNote);
    const bool sh = isShiftedPad || shiftHeld_[deck] || anyShift;
    if (sh && down)
        markShiftUsed();
    return translatePadTrigger(deck, padIdx, down, sh, outEvent);
}

bool MixtrackGoMap::translateDeckCc(uint8_t deck,
                                    int cc,
                                    int val,
                                    bool anyShift,
                                    ControlEvent& outEvent) noexcept
{
    const bool sh = shiftHeld_[deck] || anyShift;
    outEvent.deck = deck;

    if (cc == profile_.ccJogWheel)
    {
        const int delta = decodeTwosComplement7Bit(val);
        if (sh)
        {
            markShiftUsed();
            outEvent.id = ControlId::JogDeltaTicks;
            outEvent.intValue = delta * 8; // Shift + Jog = fast scrub!
            return true;
        }
        outEvent.id = jogTouched_[deck] ? ControlId::JogDeltaTicks : ControlId::JogNudgeRim;
        outEvent.intValue = delta;
        return true;
    }
    if (cc == profile_.ccPitchMsb)
    {
        pitchMsbCache_[deck] = static_cast<uint8_t>(val);
        const int val14 = (val << 7) | static_cast<int>(pitchLsbCache_[deck]);
        outEvent.id = ControlId::PitchFader;
        outEvent.floatValue = decodeBipolar14Bit(val14);
        return true;
    }
    if (cc == profile_.ccPitchLsb)
    {
        pitchLsbCache_[deck] = static_cast<uint8_t>(val);
        const int val14 = (static_cast<int>(pitchMsbCache_[deck]) << 7) | val;
        outEvent.id = ControlId::PitchFader;
        outEvent.floatValue = decodeBipolar14Bit(val14);
        return true;
    }
    if (cc == profile_.ccFilter)
    {
        outEvent.id = ControlId::FilterOrLowEq;
        outEvent.floatValue = decodeBipolar7Bit(val);
        return true;
    }
    if (cc == profile_.ccChannelLevel)
    {
        outEvent.id = ControlId::ChannelLevel;
        outEvent.floatValue = static_cast<float>(val) / 127.0f;
        return true;
    }
    return false;
}

bool MixtrackGoMap::translateMixerCc(int cc,
                                     int val,
                                     bool anyShift,
                                     ControlEvent& outEvent) noexcept
{
    if (cc == profile_.ccCrossfaderMsb)
    {
        xfaderMsbCache_ = static_cast<uint8_t>(val);
        outEvent.id = ControlId::CrossfaderPos;
        outEvent.floatValue = static_cast<float>(val) / 127.0f;
        return true;
    }
    if (cc == profile_.ccCrossfaderLsb)
    {
        const int val14 = (static_cast<int>(xfaderMsbCache_) << 7) | val;
        outEvent.id = ControlId::CrossfaderPos;
        outEvent.floatValue = static_cast<float>(val14) / 16383.0f;
        return true;
    }
    if (cc == profile_.ccMainLevel)
    {
        outEvent.id = ControlId::MainLevel;
        outEvent.floatValue = static_cast<float>(val) / 127.0f;
        return true;
    }
    if (cc == profile_.ccCueLevel)
    {
        const float norm = static_cast<float>(val) / 127.0f;
        if (anyShift)
        {
            markShiftUsed();
            // Matches APVTS cutInLag NormalisableRange(0.005f, 0.50f, skew=0.55f) 1:1
            // so fine scratch cut precision fills the lower half and full CW reaches 0.50 linear crossfade.
            constexpr float kMinLag = 0.005f;
            constexpr float kMaxLag = 0.50f;
            constexpr float kInvSkew = 1.0f / 0.55f;
            outEvent.id = ControlId::CutInLag;
            outEvent.floatValue = kMinLag + (kMaxLag - kMinLag) * std::pow(norm, kInvSkew);
            return true;
        }
        outEvent.id = ControlId::CueLevel;
        outEvent.floatValue = norm;
        return true;
    }
    if (cc == profile_.ccBrowseEncoder)
    {
        outEvent.id = ControlId::BrowseDelta;
        outEvent.intValue = decodeTwosComplement7Bit(val);
        return true;
    }
    return false;
}

bool MixtrackGoMap::translateMixerNote(int note, bool anyShift, ControlEvent& outEvent) noexcept
{
    if (note == profile_.noteLoad1 || note == profile_.noteLoad2)
    {
        const uint8_t deck = (note == profile_.noteLoad1) ? 0u : 1u;
        outEvent.deck = deck;
        if (anyShift)
        {
            markShiftUsed();
            outEvent.id = (deck == 0) ? ControlId::FilterModeToggle : ControlId::RandomSample;
            outEvent.intValue = 1;
            return true;
        }
        const uint64_t nowMs = steadyMillis();
        const bool isDoubleTap = (nowMs - lastLoadTapMs_[deck]) < 350u;
        lastLoadTapMs_[deck] = nowMs;
        outEvent.id = ControlId::LoadTrack;
        outEvent.intValue = isDoubleTap ? 2 : 1; // Double-tap = Instant Doubles!
        return true;
    }
    if (note == profile_.noteBrowsePush)
    {
        if (anyShift) markShiftUsed();
        outEvent.id = anyShift ? ControlId::FlipModeToggle : ControlId::BrowsePush;
        outEvent.intValue = 1;
        return true;
    }
    if (note == profile_.noteFadeFx)
    {
        if (anyShift) markShiftUsed();
        outEvent.id = anyShift ? ControlId::FadeFxCyclePreset : ControlId::FadeFxToggle;
        outEvent.intValue = 1;
        return true;
    }
    return false;
}

bool MixtrackGoMap::translateHardwareMidi(const juce::MidiMessage& msg,
                                          int sampleOffset,
                                          ControlEvent& outEvent) noexcept
{
    outEvent = {};
    outEvent.sampleOffset = sampleOffset;

    if (msg.isSysEx())
        return false;

    const int ch = msg.getChannel() - 1; // 0-indexed (0..15)
    const bool anyShift = shiftHeld_[0] || shiftHeld_[1];
    const bool isNote = msg.isNoteOn() || msg.isNoteOff();
    const bool down = msg.isNoteOn() && msg.getVelocity() > 0;

    if (isNote && (ch == profile_.deck1Chan || ch == profile_.deck2Chan))
        return translateDeckNote(ch == profile_.deck1Chan ? 0u : 1u, msg.getNoteNumber(), down, anyShift, outEvent);

    if (isNote && (ch == profile_.padDeck1Chan || ch == profile_.padDeck2Chan))
        return translatePadChannelNote(ch == profile_.padDeck1Chan ? 0u : 1u, msg.getNoteNumber(), down, anyShift, outEvent);

    if (msg.isController() && (ch == profile_.deck1Chan || ch == profile_.deck2Chan))
        return translateDeckCc(ch == profile_.deck1Chan ? 0u : 1u, msg.getControllerNumber(), msg.getControllerValue(), anyShift, outEvent);

    if (ch == profile_.mixerChan)
    {
        outEvent.deck = 0xFFu;
        if (msg.isController())
            return translateMixerCc(msg.getControllerNumber(), msg.getControllerValue(), anyShift, outEvent);
        if (down)
            return translateMixerNote(msg.getNoteNumber(), anyShift, outEvent);
    }

    return false;
}

void MixtrackGoMap::emitModeIndicatorLeds(size_t deck,
                                          int padCh,
                                          PadBank bank,
                                          std::vector<juce::MidiMessage>& outMessages)
{
    if (hasLedCache_ && bank == lastLedState_.padBank[deck])
        return;

    // Emit the 4 hardware Pad Mode Indicator LEDs FIRST (94 01..04 Deck 1, 95 01..04 Deck 2):
    //   LED 1 (0x01) = Hot Cues, LED 2 (0x02) = Loops, LED 3 (0x03) = Pad FX, LED 4 (0x04) = Stems
    activePadBank_[deck] = bank;
    for (size_t m = 0; m < 4; ++m)
    {
        bool lit = false;
        if (bank == PadBank::HotCues && m == 0) lit = true;
        else if (bank == PadBank::LoopsGo && m == 1) lit = true;
        else if (bank == PadBank::PadFxGo && m == 2) lit = true;
        else if (bank == PadBank::Stems && m == 3) lit = true;
        else if (bank == PadBank::PitchSynth && (m == 1 || m == 2)) lit = true;

        const uint8_t vel = lit ? 0x7Fu : 0x00u;
        outMessages.push_back(
            juce::MidiMessage::noteOn(padCh + 1, static_cast<int>(profile_.modeLedNotes[m]), vel));
    }
}

void MixtrackGoMap::emitDeckPadLeds(size_t deck,
                                    int padCh,
                                    const ScratchEngine::LedState& cur,
                                    std::vector<juce::MidiMessage>& outMessages)
{
    const PadBank bank = cur.padBank[deck];
    const bool padsDirty = ! hasLedCache_
                           || bank != lastLedState_.padBank[deck]
                           || cur.sliceLoopPad[deck] != lastLedState_.sliceLoopPad[deck]
                           || cur.activeLoopPad[deck] != lastLedState_.activeLoopPad[deck]
                           || cur.cueSet[deck] != lastLedState_.cueSet[deck]
                           || cur.stemActive[deck] != lastLedState_.stemActive[deck];
    if (! padsDirty)
        return;

    const int8_t loopPad = cur.sliceLoopPad[deck];
    const int8_t autoLoopPad = cur.activeLoopPad[deck];
    for (int p = 0; p < 4; ++p)
    {
        uint8_t padVel = 0x01u;
        switch (bank)
        {
            case PadBank::HotCues:
                if (loopPad >= 0)
                    padVel = (p == loopPad) ? 0x7Fu : 0x01u;
                else
                    padVel = cur.cueSet[deck][static_cast<size_t>(p)] ? 0x7Fu : 0x01u;
                break;
            case PadBank::LoopsGo:
                padVel = (p == autoLoopPad) ? 0x7Fu : 0x01u;
                break;
            case PadBank::PadFxGo:
            case PadBank::PitchSynth:
                padVel = 0x01u;
                break;
            case PadBank::Stems:
                padVel = cur.stemActive[deck][static_cast<size_t>(p)] ? 0x7Fu : 0x00u;
                break;
        }
        outMessages.push_back(
            juce::MidiMessage::noteOn(padCh + 1, static_cast<int>(profile_.padBaseNote) + p, padVel));
        outMessages.push_back(
            juce::MidiMessage::noteOn(padCh + 1, static_cast<int>(profile_.padShiftBaseNote) + p, padVel));
    }
}

void MixtrackGoMap::buildLedDiffMessages(const ScratchEngine::LedState& currentState,
                                         std::vector<juce::MidiMessage>& outMessages)
{
    auto emitNoteLed = [&](int chan0, uint8_t note, bool on, bool prev, uint8_t offVel = 0x01u) {
        if (! hasLedCache_ || on != prev)
        {
            const uint8_t vel = on ? 0x7Fu : offVel;
            outMessages.push_back(juce::MidiMessage::noteOn(chan0 + 1, static_cast<int>(note), vel));
        }
    };

    for (size_t d = 0; d < 2; ++d)
    {
        const int ch = (d == 0) ? profile_.deck1Chan : profile_.deck2Chan;
        const int padCh = (d == 0) ? profile_.padDeck1Chan : profile_.padDeck2Chan;

        emitModeIndicatorLeds(d, padCh, currentState.padBank[d], outMessages);
        emitNoteLed(ch, profile_.notePlay, currentState.playLit[d], lastLedState_.playLit[d], 0x01u);
        emitNoteLed(ch, profile_.noteCue, currentState.cueLit[d], lastLedState_.cueLit[d], 0x01u);
        emitNoteLed(ch, profile_.noteSync, currentState.syncLit[d], lastLedState_.syncLit[d], 0x01u);
        emitNoteLed(ch, profile_.notePfl, currentState.pflLit[d], lastLedState_.pflLit[d], 0x00u);
        emitNoteLed(ch, profile_.noteAcapella, currentState.acapellaLit[d], lastLedState_.acapellaLit[d], 0x01u);
        emitNoteLed(ch, profile_.noteInstrumental, currentState.instrumentalLit[d], lastLedState_.instrumentalLit[d], 0x01u);
        emitDeckPadLeds(d, padCh, currentState, outMessages);
    }

    emitNoteLed(profile_.mixerChan, profile_.noteFadeFx, currentState.fadeFxArmed, lastLedState_.fadeFxArmed, 0x01u);

    lastLedState_ = currentState;
    hasLedCache_ = true;
}

} // namespace miniscratch
