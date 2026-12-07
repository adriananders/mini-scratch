// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ControlEvent.h"
#include "../dsp/ScratchEngine.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <array>
#include <cstdint>
#include <vector>

namespace miniscratch
{

// Verified Numark MixTrack Go (VID 0x15E4, PID 0x005B) MIDI / SysEx / LED hardware map.
// All default bytes captured directly from live MixTrack Go hardware and overridable via
// `mixtrack_go_map.json` without recompiling.
class MixtrackGoMap
{
public:
    struct Profile
    {
        juce::String deviceNameMatch { "MixTrack Go" };
        juce::String altNameMatch { "DJ2GO2" };
        uint16_t usbVendorId { 0x15E4u };  // Numark / inMusic
        uint16_t usbProductId { 0x005Bu }; // Numark MixTrack Go
        double intervalsPerRev { 256.0 };  // Measured live on MixTrack Go optical jog encoder

        // MIDI channels (0-indexed: Ch 1=0, Ch 2=1, Pads Ch 5/6=4/5, Mixer Ch 16=15)
        uint8_t deck1Chan { 0 };
        uint8_t deck2Chan { 1 };
        uint8_t padDeck1Chan { 4 };
        uint8_t padDeck2Chan { 5 };
        uint8_t mixerChan { 15 };

        // Deck Note numbers (on deck1Chan / deck2Chan: 0x90 / 0x91)
        uint8_t notePlay { 0x00 };
        uint8_t noteCue { 0x01 };
        uint8_t noteSync { 0x02 };
        uint8_t noteJogTouch { 0x50 };     // Live verified: 90 50 7F / 80 50 00!
        uint8_t noteShift { 0x20 };        // Optional dedicated shift fallback
        uint8_t notePfl { 0x1B };          // Live verified: 90 1B / 91 1B (Headphone PFL)
        uint8_t notePflShift { 0x54 };     // Live verified: 90 54 / 91 54 (Shift + Headphone PFL!)
        uint8_t noteAcapella { 0x46 };     // Live verified: 90 46 / 91 46!
        uint8_t noteInstrumental { 0x48 }; // Live verified: 90 48 / 91 48!

        // Deck CC numbers (on deck1Chan / deck2Chan: 0xB0 / 0xB1)
        uint8_t ccJogWheel { 0x06 };       // Signed 2's complement relative ticks
        uint8_t ccPitchMsb { 0x09 };       // 14-bit Pitch Fader MSB
        uint8_t ccPitchLsb { 0x29 };       // 14-bit Pitch Fader LSB
        uint8_t ccFilter { 0x1A };         // Bipolar Filter / Low EQ
        uint8_t ccChannelLevel { 0x16 };   // Channel Level knob

        // Mixer CC / Notes (on mixerChan = 15: 0xBF / 0x9F)
        uint8_t ccCrossfaderMsb { 0x08 };  // Crossfader (0..127)
        uint8_t ccCrossfaderLsb { 0x28 };
        uint8_t ccMainLevel { 0x0A };      // Main Level knob
        uint8_t ccCueLevel { 0x0C };       // Live verified: BF 0C!
        uint8_t ccBrowseEncoder { 0x00 };  // Browse rotary (+1 / -1)
        uint8_t noteBrowsePush { 0x07 };   // Live verified: 9F 07!
        uint8_t noteLoad1 { 0x02 };        // Live verified: 9F 02!
        uint8_t noteLoad2 { 0x03 };        // Live verified: 9F 03!
        uint8_t noteFadeFx { 0x46 };       // Live verified: 9F 46!

        // Pad Mode / Shift button, 4 Mode Indicator LEDs & 4 Performance Pads (on 0x94 / 0x95)
        // Live verified: MixTrack Go sends 90/91 20 for Shift, 94/95 00 for Mode,
        // 94/95 01..04 control the 4 physical Mode LEDs (1=Cue, 2=Loop, 3=FX/Sampler, 4=Stems),
        // 94/95 14..17 are normal Pads 1-4, and 94/95 1C..1F are Shift + Pads 1-4!
        uint8_t notePadModeShift { 0x00 }; // Tap = cycle 4 Pad Modes, Hold + control = Shift layer!
        std::array<uint8_t, 4> modeLedNotes { 0x01, 0x02, 0x03, 0x04 };
        uint8_t padBaseNote { 0x14 };      // Normal Pads 1-4: 0x14, 0x15, 0x16, 0x17
        uint8_t padShiftBaseNote { 0x1C }; // Hardware Shift + Pads 1-4: 0x1C, 0x1D, 0x1E, 0x1F
    };

    MixtrackGoMap() = default;

    void setProfile(const Profile& p) noexcept { profile_ = p; }
    [[nodiscard]] const Profile& getProfile() const noexcept { return profile_; }

    bool loadProfileJson(const juce::File& jsonFile);
    bool saveProfileJson(const juce::File& jsonFile) const;

    // Exit Demo Attract Lightshow + Serato Host Control + Physical Knob/Fader Status Dump SysEx
    [[nodiscard]] static std::vector<juce::MidiMessage> buildInitHandshakeMessages();
    [[nodiscard]] static std::vector<juce::MidiMessage> buildShutdownMessages();

    // Translate one raw hardware MIDI message from MixTrack Go into a lock-free ControlEvent.
    bool translateHardwareMidi(const juce::MidiMessage& msg,
                               int sampleOffset,
                               ControlEvent& outEvent) noexcept;

    // Generate minimal MIDI LED update diff messages to keep hardware illuminated
    void buildLedDiffMessages(const ScratchEngine::LedState& currentState,
                              std::vector<juce::MidiMessage>& outMessages);

    void resetLedCache() noexcept { hasLedCache_ = false; }
    void setDeckPadBank(int deck, PadBank bank) noexcept
    {
        if (deck >= 0 && deck < 2)
            activePadBank_[static_cast<size_t>(deck)] = bank;
    }

private:
    void markShiftUsed() noexcept;
    bool translateDeckNote(uint8_t deck, int note, bool down, bool anyShift, ControlEvent& outEvent) noexcept;
    bool translateDeckButtonDown(uint8_t deck, int note, bool sh, ControlEvent& outEvent) noexcept;
    bool translatePadChannelNote(uint8_t deck, int note, bool down, bool anyShift, ControlEvent& outEvent) noexcept;
    bool translatePadTrigger(uint8_t deck, int padIdx, bool down, bool sh, ControlEvent& outEvent) noexcept;
    bool translateDeckCc(uint8_t deck, int cc, int val, bool anyShift, ControlEvent& outEvent) noexcept;
    bool translateMixerCc(int cc, int val, bool anyShift, ControlEvent& outEvent) noexcept;
    bool translateMixerNote(int note, bool anyShift, ControlEvent& outEvent) noexcept;
    void emitModeIndicatorLeds(size_t deck, int padCh, PadBank bank, std::vector<juce::MidiMessage>& outMessages);
    void emitDeckPadLeds(size_t deck, int padCh, const ScratchEngine::LedState& cur,
                         std::vector<juce::MidiMessage>& outMessages);

    Profile profile_ {};
    std::array<bool, 2> shiftHeld_ { false, false };
    std::array<bool, 2> shiftUsedAsModifier_ { false, false };
    std::array<bool, 2> jogTouched_ { false, false };
    std::array<PadBank, 2> activePadBank_ { PadBank::HotCues, PadBank::HotCues };
    std::array<uint8_t, 2> pitchMsbCache_ { 64, 64 };
    std::array<uint8_t, 2> pitchLsbCache_ { 0, 0 };
    uint8_t xfaderMsbCache_ { 64 };
    std::array<uint64_t, 2> lastLoadTapMs_ { 0, 0 };

    bool hasLedCache_ { false };
    ScratchEngine::LedState lastLedState_ {};
};

} // namespace miniscratch
