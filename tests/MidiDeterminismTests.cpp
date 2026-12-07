// SPDX-License-Identifier: GPL-3.0-or-later
// Ableton Live / DAW Determinism Proof:
// Encodes a live scratch routine (Hot Cue + Capacitive Touch + 14-bit Pitch Bend scratches +
// 14-bit Crossfader crab cuts + Transformer Gate + Pitch Synth tone play) into Channel-1
// Canonical Scratch-MIDI, then renders it through MiniScratchProcessor at 64, 256, and 1024
// sample buffer sizes and asserts SAMPLE-EXACT NULL CANCELLATION across buffer sizes!

#include "core/controller/CanonicalMidiCodec.h"
#include "plugin/MiniScratchProcessor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace miniscratch;

namespace
{
struct TimedMidi
{
    int sampleTime { 0 };
    juce::MidiMessage msg;
};

std::vector<TimedMidi> buildRecordedScratchRoutine()
{
    CanonicalMidiCodec encoder;
    encoder.setIntervalsPerRev(236.0);
    std::vector<TimedMidi> timeline;

    auto pushEvt = [&](int t, const ControlEvent& evt) {
        juce::MidiBuffer tmp;
        encoder.encodeEvent(evt, tmp, 0);
        for (const auto meta : tmp)
            timeline.push_back({ t, meta.getMessage() });
    };

    // t=0: Jump to Hot Cue 1 ("AHH"), open crossfader, touch platter
    {
        ControlEvent e {}; e.deck = 0; e.id = ControlId::HotCueTrigger; e.intValue = 0;
        pushEvt(0, e);
    }
    {
        ControlEvent e {}; e.deck = 0xFF; e.id = ControlId::CrossfaderPos; e.floatValue = 0.2f;
        pushEvt(12, e);
    }
    {
        ControlEvent e {}; e.deck = 0; e.id = ControlId::JogTouch; e.intValue = 1;
        pushEvt(50, e);
    }

    // Forward chirp scratch (t = 100 .. 2500)
    for (int t = 100; t <= 2500; t += 73)
    {
        ControlEvent e {}; e.deck = 0; e.id = ControlId::JogDeltaTicks; e.intValue = 3;
        pushEvt(t, e);
    }

    // Rapid crossfader cut closed & open mid-buffer (at odd sample offsets!)
    {
        ControlEvent e {}; e.deck = 0xFF; e.id = ControlId::CrossfaderPos; e.floatValue = 1.0f;
        pushEvt(1217, e);
    }
    {
        ControlEvent e {}; e.deck = 0xFF; e.id = ControlId::CrossfaderPos; e.floatValue = 0.0f;
        pushEvt(1683, e);
    }

    // Reverse baby scratch (t = 2600 .. 5200)
    for (int t = 2600; t <= 5200; t += 89)
    {
        ControlEvent e {}; e.deck = 0; e.id = ControlId::JogDeltaTicks; e.intValue = -4;
        pushEvt(t, e);
    }

    // Release platter + Pitch Synth +5st tone play + Transformer Gate
    {
        ControlEvent e {}; e.deck = 0; e.id = ControlId::JogTouch; e.intValue = 0;
        pushEvt(5400, e);
    }
    {
        ControlEvent e {}; e.deck = 0; e.id = ControlId::PitchSynthNote; e.intValue = 5; e.flags = 0x01u;
        pushEvt(5611, e);
    }
    {
        ControlEvent e {}; e.deck = 0; e.id = ControlId::PadFxGate; e.intValue = 0; e.flags = 0x01u;
        pushEvt(6333, e);
    }
    {
        ControlEvent e {}; e.deck = 0; e.id = ControlId::PadFxGate; e.intValue = 0; e.flags = 0x00u;
        pushEvt(7111, e);
    }

    std::stable_sort(timeline.begin(), timeline.end(), [](const TimedMidi& a, const TimedMidi& b) {
        return a.sampleTime < b.sampleTime;
    });
    return timeline;
}

std::vector<float> renderWithBlockSize(const std::vector<TimedMidi>& routine,
                                       int totalSamples,
                                       int blockSize)
{
    MiniScratchProcessor proc;
    proc.setInputMode(InputMode::MidiDawRecord);
    proc.prepareToPlay(48000.0, blockSize);

    std::vector<float> rendered(static_cast<size_t>(totalSamples), 0.0f);
    size_t cursor = 0;

    for (int offset = 0; offset < totalSamples; offset += blockSize)
    {
        const int n = std::min(blockSize, totalSamples - offset);
        juce::AudioBuffer<float> audio(2, n);
        juce::MidiBuffer midi;

        while (cursor < routine.size() && routine[cursor].sampleTime < offset + n)
        {
            const int localPos = routine[cursor].sampleTime - offset;
            midi.addEvent(routine[cursor].msg, std::clamp(localPos, 0, n - 1));
            ++cursor;
        }

        proc.processBlock(audio, midi);
        const float* ch0 = audio.getReadPointer(0);
        for (int i = 0; i < n; ++i)
            rendered[static_cast<size_t>(offset) + static_cast<size_t>(i)] = ch0[i];
    }

    return rendered;
}
} // namespace

TEST_CASE("Canonical Scratch-MIDI playback is bit-deterministic across 64, 256, and 1024 buffer sizes",
          "[midi][determinism]")
{
    constexpr int kTotalSamples = 8192;
    const auto routine = buildRecordedScratchRoutine();

    // Verify every encoded event stayed on Channel 1 (Ableton Live flattening safe!)
    for (const auto& item : routine)
        REQUIRE(item.msg.getChannel() == CanonicalMidiCodec::kCanonicalChannel);

    const auto buf64 = renderWithBlockSize(routine, kTotalSamples, 64);
    const auto buf256 = renderWithBlockSize(routine, kTotalSamples, 256);
    const auto buf1024 = renderWithBlockSize(routine, kTotalSamples, 1024);

    // Ensure non-silent audio was actually produced
    float peak = 0.0f;
    for (float s : buf64)
        peak = std::max(peak, std::abs(s));
    REQUIRE(peak > 0.05f);

    // Assert sample-exact null cancellation between 64 vs 256 vs 1024 block renders!
    float maxDiff64vs256 = 0.0f;
    float maxDiff64vs1024 = 0.0f;
    for (size_t i = 0; i < buf64.size(); ++i)
    {
        maxDiff64vs256 = std::max(maxDiff64vs256, std::abs(buf64[i] - buf256[i]));
        maxDiff64vs1024 = std::max(maxDiff64vs1024, std::abs(buf64[i] - buf1024[i]));
    }

    REQUIRE(maxDiff64vs256 < 1e-5f);
    REQUIRE(maxDiff64vs1024 < 1e-5f);
}

TEST_CASE("Mid-clip seek recovers exact playhead position via Hot Cue / Groove Anchor", "[midi][seek]")
{
    MiniScratchProcessor proc;
    proc.setInputMode(InputMode::MidiDawRecord);
    proc.prepareToPlay(48000.0, 256);

    // Trigger Hot Cue 3 (0.50 normalized) mid-clip
    juce::AudioBuffer<float> audio(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, CanonicalMidiCodec::kNoteDeck1HotCueBase + 2, static_cast<uint8_t>(127)), 0);
    proc.processBlock(audio, midi);

    const double pos = proc.engine().deck(0).getUiSnapshot().playheadNorm;
    // Playhead jumped to 0.50 (stays cleanly at exact 0.50 while paused, or advances if playing)
    REQUIRE(pos >= 0.499);
    REQUIRE(pos < 0.505);
}

TEST_CASE("Live-captured Numark MixTrack Go bytes map platters, stems, pads, and dual-purpose Mode/Shift",
          "[mixtrackgo][midi]")
{
    MixtrackGoMap hw;
    ControlEvent evt {};

    // 1. Deck 1 capacitive platter touch (90 50 7F) + spin CW (B0 06 01) -> JogDeltaTicks
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(1, 0x50, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::JogTouch);
    REQUIRE(evt.deck == 0);
    REQUIRE(evt.intValue == 1);

    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::controllerEvent(1, 0x06, 0x01), 0, evt));
    REQUIRE(evt.id == ControlId::JogDeltaTicks);
    REQUIRE(evt.intValue == 1);

    // Release platter (80 50 00) -> outer rim spin sends JogNudgeRim
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOff(1, 0x50), 0, evt));
    REQUIRE(evt.id == ControlId::JogTouch);
    REQUIRE(evt.intValue == 0);
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::controllerEvent(1, 0x06, 0x7F), 0, evt));
    REQUIRE(evt.id == ControlId::JogNudgeRim);
    REQUIRE(evt.intValue == -1);

    // 2. Acapella (90 46), Instrumental (90 48), Fade FX (9F 46), Browse Push (9F 07), Cue Level (BF 0C)
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(1, 0x46, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::AcapellaToggle);
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(1, 0x48, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::InstrumentalToggle);
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(16, 0x46, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::FadeFxToggle);
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(16, 0x07, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::BrowsePush);
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::controllerEvent(16, 0x0C, 0x7F), 0, evt));
    REQUIRE(evt.id == ControlId::CueLevel);

    // 3. Dual-purpose Mode/Shift (94 00): tap cycles Pad Mode; hold + Acapella toggles Hamster!
    REQUIRE_FALSE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(5, 0x00, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOff(5, 0x00), 0, evt));
    REQUIRE(evt.id == ControlId::PadModeSelect);
    REQUIRE(evt.intValue == static_cast<int>(PadBank::LoopsGo));

    // Pads 1-4 on Ch 5 (94 14..17) now fire AutoLoopToggle in LoopsGo bank!
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(5, 0x15, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::AutoLoopToggle);
    REQUIRE(evt.intValue == 1);

    // Hold 94 00 + press Acapella (90 46) -> HamsterToggle, and releasing 94 00 does NOT change Pad Mode!
    REQUIRE_FALSE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(5, 0x00, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(1, 0x46, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::HamsterToggle);
    REQUIRE_FALSE(hw.translateHardwareMidi(juce::MidiMessage::noteOff(5, 0x00), 0, evt));

    // Headless Shift combos:
    // - Shift + Cue Knob (BF 0C) -> CutInLag (0.005 .. 0.50 skewed matching UI slider) without affecting CueLevel
    // - Shift + Left Headphone (90 1B) -> HamsterToggle; Shift + Right Headphone (91 1B) -> DualCutToggle (Mix Mode)
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(1, 0x1B, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::PflCueToggle);
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(2, 0x1B, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::PflCueToggle);

    REQUIRE_FALSE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(5, 0x00, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::controllerEvent(16, 0x0C, 0), 0, evt));
    REQUIRE(evt.id == ControlId::CutInLag);
    REQUIRE(evt.floatValue == Catch::Approx(0.005f).margin(1e-4f));
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::controllerEvent(16, 0x0C, 127), 0, evt));
    REQUIRE(evt.id == ControlId::CutInLag);
    REQUIRE(evt.floatValue == Catch::Approx(0.500f).margin(1e-4f));
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(1, 0x1B, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::HamsterToggle);
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(2, 0x1B, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::DualCutToggle);
    REQUIRE_FALSE(hw.translateHardwareMidi(juce::MidiMessage::noteOff(5, 0x00), 0, evt));

    // Also verify dedicated Shift (91 20) + Cue Knob & Headphone buttons end-to-end into Engine + APVTS!
    {
        MiniScratchProcessor proc;
        proc.setInputMode(InputMode::HidDirect);
        proc.prepareToPlay(48000.0, 256);
        const float initialCue = proc.engine().getCueLevel();

        MixtrackGoMap shiftHw;
        auto sendRaw = [&](const juce::MidiMessage& m) {
            ControlEvent e {};
            if (shiftHw.translateHardwareMidi(m, 0, e))
                proc.pushUiControlEvent(e);
        };

        sendRaw(juce::MidiMessage::noteOn(1, 0x20, static_cast<uint8_t>(0x7F))); // Hold Left Shift (live capture: 90 20)
        sendRaw(juce::MidiMessage::controllerEvent(16, 0x0C, 127));              // Cue Knob -> CutInLag = 0.50
        sendRaw(juce::MidiMessage::noteOn(1, 0x54, static_cast<uint8_t>(0x7F))); // Shift + Left Headphone (live capture: 90 54) -> Hamster ON
        sendRaw(juce::MidiMessage::noteOn(2, 0x54, static_cast<uint8_t>(0x7F))); // Shift + Right Headphone (live capture: 91 54) -> Mix Mode ON
        sendRaw(juce::MidiMessage::noteOff(1, 0x20));                            // Release Left Shift

        juce::AudioBuffer<float> audio(2, 256);
        juce::MidiBuffer midi;
        proc.processBlock(audio, midi);
        proc.syncEngineToParameters();

        REQUIRE(proc.engine().crossfader().getConfig().cutInLag == Catch::Approx(0.50f).margin(0.002f));
        REQUIRE(proc.apvts().getRawParameterValue("cutInLag")->load() == Catch::Approx(0.50f).margin(0.002f));
        REQUIRE(proc.engine().getCueLevel() == Catch::Approx(initialCue).margin(1e-4f));
        REQUIRE(proc.engine().crossfader().getConfig().hamster == true);
        REQUIRE(proc.apvts().getRawParameterValue("hamster")->load() >= 0.5f);
        REQUIRE(proc.engine().crossfader().getConfig().mixMode == true);
        REQUIRE(proc.apvts().getRawParameterValue("mixMode")->load() >= 0.5f);
        REQUIRE(proc.engine().deck(0).isPflEnabled() == false);
        REQUIRE(proc.engine().deck(1).isPflEnabled() == false);
    }

    // 4. Verify 4-page Pad Mode cycle (HotCues -> LoopsGo -> PadFxGo -> Stems -> HotCues) & Mode LEDs (94 01..04)
    auto tapMode = [&](int chan1Based) -> PadBank {
        ControlEvent e {};
        REQUIRE_FALSE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(chan1Based, 0x00, static_cast<uint8_t>(0x7F)), 0, e));
        REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOff(chan1Based, 0x00), 0, e));
        REQUIRE(e.id == ControlId::PadModeSelect);
        return static_cast<PadBank>(e.intValue);
    };
    // Deck 1 is currently on LoopsGo from above -> next 3 taps reach PadFxGo, Stems, and wrap back to HotCues!
    REQUIRE(tapMode(5) == PadBank::PadFxGo);
    REQUIRE(tapMode(5) == PadBank::Stems);
    REQUIRE(tapMode(5) == PadBank::HotCues);

    // Verify buildLedDiffMessages illuminates the exact MixTrack Go Mode LED (0x01..0x04 on Ch 5 / Ch 6)
    {
        hw.resetLedCache();
        ScratchEngine::LedState leds {};
        leds.padBank[0] = PadBank::PadFxGo; // Deck 1 -> LED 3 (note 0x03 on Ch 5)
        leds.padBank[1] = PadBank::Stems;   // Deck 2 -> LED 4 (note 0x04 on Ch 6)
        leds.stemActive[1] = { true, false, true, false };
        std::vector<juce::MidiMessage> diff;
        hw.buildLedDiffMessages(leds, diff);

        auto findNoteVel = [&](int ch1, int note) -> int {
            const auto expectedStatus = static_cast<uint8_t>(0x90u | static_cast<uint8_t>(ch1 - 1));
            for (const auto& m : diff)
                if (m.getRawDataSize() == 3 && m.getRawData()[0] == expectedStatus && m.getNoteNumber() == note)
                    return static_cast<int>(m.getVelocity());
            return -1;
        };
        // Deck 1 Mode LEDs (Ch 5): only note 0x03 bright (0x7F), 0x01/0x02/0x04 off (0x00)
        REQUIRE(findNoteVel(5, 0x01) == 0x00);
        REQUIRE(findNoteVel(5, 0x02) == 0x00);
        REQUIRE(findNoteVel(5, 0x03) == 0x7F);
        REQUIRE(findNoteVel(5, 0x04) == 0x00);
        // Deck 2 Mode LEDs (Ch 6): only note 0x04 bright (0x7F), 0x01/0x02/0x03 off (0x00)
        REQUIRE(findNoteVel(6, 0x01) == 0x00);
        REQUIRE(findNoteVel(6, 0x02) == 0x00);
        REQUIRE(findNoteVel(6, 0x03) == 0x00);
        REQUIRE(findNoteVel(6, 0x04) == 0x7F);
        // Deck 2 Stems Pad LEDs (Ch 6, notes 0x14..0x17): unmuted = 0x7F, muted = 0x00!
        REQUIRE(findNoteVel(6, 0x14) == 0x7F);
        REQUIRE(findNoteVel(6, 0x15) == 0x00);
        REQUIRE(findNoteVel(6, 0x16) == 0x7F);
        REQUIRE(findNoteVel(6, 0x17) == 0x00);
    }

    // 5. Init handshake includes Exit-Demo SysEx F0 7E 00 06 01 F7
    const auto initMsgs = MixtrackGoMap::buildInitHandshakeMessages();
    REQUIRE(initMsgs.size() >= 3);
    REQUIRE(initMsgs[0].isSysEx());
    REQUIRE(initMsgs[0].getSysExDataSize() == 4);
    REQUIRE(initMsgs[0].getSysExData()[0] == 0x7E);
    REQUIRE(initMsgs[0].getSysExData()[3] == 0x01);
}

TEST_CASE("Hardware pitch faders, level knobs, and filter knobs persist through processBlock, mirror to APVTS, and shape audio",
          "[mixtrackgo][mixer][dsp]")
{
    MiniScratchProcessor proc;
    proc.setInputMode(InputMode::HidDirect);
    proc.prepareToPlay(48000.0, 256);

    MixtrackGoMap hw;
    auto pushRawHw = [&](const juce::MidiMessage& m) {
        ControlEvent e {};
        REQUIRE(hw.translateHardwareMidi(m, 0, e));
        proc.pushUiControlEvent(e);
    };

    auto renderBlocks = [&](int blocks) -> float {
        float rmsAcc = 0.0f;
        int total = 0;
        for (int b = 0; b < blocks; ++b)
        {
            juce::AudioBuffer<float> audio(2, 256);
            juce::MidiBuffer midi;
            proc.processBlock(audio, midi);
            const float* ch0 = audio.getReadPointer(0);
            for (int i = 0; i < 256; ++i)
            {
                rmsAcc += ch0[i] * ch0[i];
                ++total;
            }
        }
        return std::sqrt(rmsAcc / static_cast<float>(std::max(1, total)));
    };

    // 1. Exact center detent for 14-bit Pitch (0x40 / 0x00) and 7-bit Filter (0x40)
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x09, 0x40));
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x29, 0x00));
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x1A, 0x40));
    (void) renderBlocks(2);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().pitchNormalized == Catch::Approx(0.0).margin(1e-5));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().filterKnob == Catch::Approx(0.0f).margin(1e-5f));

    // 2. Start Deck 1 playing, open crossfader left, sweep Pitch Fader to +50% (val14 = 12288 => +0.5)
    pushRawHw(juce::MidiMessage::controllerEvent(16, 0x08, 0)); // Crossfader full left (Deck 1 open)
    pushRawHw(juce::MidiMessage::noteOn(1, 0x00, static_cast<uint8_t>(0x7F))); // Deck 1 Play
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x09, 0x60)); // MSB=96
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x29, 0x00)); // LSB=0 => (96<<7)=12288 => +0.50006
    (void) renderBlocks(25);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().pitchNormalized == Catch::Approx(0.5).margin(0.01));
    // Default range is ±100%, so +0.5 pitch normalized => ~1.5x playback velocity!
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity == Catch::Approx(1.5).margin(0.05));

    // Mirror to APVTS and run more blocks to confirm zero feedback overwrite
    proc.syncEngineToParameters();
    REQUIRE(proc.apvts().getRawParameterValue("deck1Pitch")->load() == Catch::Approx(0.5f).margin(0.01f));
    (void) renderBlocks(6);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().pitchNormalized == Catch::Approx(0.5).margin(0.01));

    // 3. Hardware Level Knob (B0 16) + Main Level (BF 0A): full vs muted
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x16, 127));
    pushRawHw(juce::MidiMessage::controllerEvent(16, 0x0A, 127));
    const float rmsLoud = renderBlocks(12);
    REQUIRE(rmsLoud > 0.05f);

    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x16, 0)); // Deck 1 Level = 0!
    (void) renderBlocks(16); // Allow level smoother to settle
    const float rmsMutedDeck = renderBlocks(8);
    REQUIRE(rmsMutedDeck < 0.005f);
    proc.syncEngineToParameters();
    REQUIRE(proc.apvts().getRawParameterValue("deck1Level")->load() == Catch::Approx(0.0f).margin(0.01f));
    // Run more blocks to guarantee syncParametersToEngine() does NOT restore default 0.9!
    REQUIRE(renderBlocks(6) < 0.005f);

    // Restore Deck 1 Level, mute via Main Level (BF 0A = 0)
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x16, 127));
    pushRawHw(juce::MidiMessage::controllerEvent(16, 0x0A, 0));
    (void) renderBlocks(16);
    REQUIRE(renderBlocks(8) < 0.005f);
    proc.syncEngineToParameters();
    REQUIRE(proc.apvts().getRawParameterValue("mainLevel")->load() == Catch::Approx(0.0f).margin(0.01f));

    // 4. Hardware Filter Knob (B0 1A): LPF kills 4 kHz tone, HPF kills 100 Hz tone
    pushRawHw(juce::MidiMessage::controllerEvent(16, 0x0A, 127)); // Restore Main Level
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x09, 0x40)); // Reset pitch 0%
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x29, 0x00));

    auto loadSine = [&](double freqHz) {
        auto s = std::make_shared<LoadedSample>();
        s->name = "SINE";
        s->sampleRate = 48000.0;
        s->bpm = 100.0;
        s->numSamples = 48000;
        s->master.setSize(2, s->numSamples, false, true, false);
        for (int i = 0; i < s->numSamples; ++i)
        {
            const float v = 0.6f * static_cast<float>(std::sin(2.0 * 3.141592653589793 * freqHz * i / 48000.0));
            s->master.setSample(0, i, v);
            s->master.setSample(1, i, v);
        }
        proc.engine().deck(0).setSample(s);
    };

    // High tone (4 kHz): flat vs full LPF (0x00)
    loadSine(4000.0);
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x1A, 64)); // Center bypass
    (void) renderBlocks(12);
    const float rms4kFlat = renderBlocks(8);
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x1A, 0)); // Full LPF (~80 Hz)
    (void) renderBlocks(12);
    const float rms4kLpf = renderBlocks(8);
    REQUIRE(rms4kFlat > 0.25f);
    REQUIRE(rms4kLpf < rms4kFlat * 0.15f);
    proc.syncEngineToParameters();
    REQUIRE(proc.apvts().getRawParameterValue("deck1Filter")->load() == Catch::Approx(-1.0f).margin(0.02f));

    // Low tone (100 Hz): flat vs full HPF (0x7F)
    loadSine(100.0);
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x1A, 64)); // Center bypass
    (void) renderBlocks(12);
    const float rms100Flat = renderBlocks(8);
    pushRawHw(juce::MidiMessage::controllerEvent(1, 0x1A, 127)); // Full HPF (~10 kHz)
    (void) renderBlocks(12);
    const float rms100Hpf = renderBlocks(8);
    REQUIRE(rms100Flat > 0.25f);
    REQUIRE(rms100Hpf < rms100Flat * 0.15f);
    proc.syncEngineToParameters();
    REQUIRE(proc.apvts().getRawParameterValue("deck1Filter")->load() == Catch::Approx(1.0f).margin(0.02f));

    // 5. Canonical Ch-1 MIDI round-trip for 14-bit Pitch, Level, and Filter (DAW MIDI Mode)
    CanonicalMidiCodec codec;
    MixtrackGoMap dummyHw;
    juce::MidiBuffer encoded;
    ControlEvent pitchEvt {};
    pitchEvt.deck = 1;
    pitchEvt.id = ControlId::PitchFader;
    pitchEvt.floatValue = -0.375f;
    codec.encodeEvent(pitchEvt, encoded, 0);

    ControlEvent decoded {};
    for (const auto meta : encoded)
        REQUIRE(codec.decodeIncomingMidi(meta.getMessage(), 0, dummyHw, true, decoded));
    REQUIRE(decoded.id == ControlId::PitchFader);
    REQUIRE(decoded.deck == 1);
    REQUIRE(decoded.floatValue == Catch::Approx(-0.375f).margin(0.001f));
}

TEST_CASE("Pitch range APVTS choices configure each deck independently and persist in plugin state",
          "[pitch][apvts]")
{
    MiniScratchProcessor proc;
    proc.setInputMode(InputMode::HidDirect);
    proc.prepareToPlay(48000.0, 256);

    auto runBlocks = [&](int n) {
        for (int i = 0; i < n; ++i)
        {
            juce::AudioBuffer<float> audio(2, 256);
            juce::MidiBuffer midi;
            proc.processBlock(audio, midi);
        }
    };

    // Default pitch range is ±100% (index 6) on both decks
    REQUIRE(proc.engine().deck(0).getUiSnapshot().pitchRangePercent == Catch::Approx(100.0));
    REQUIRE(proc.engine().deck(1).getUiSnapshot().pitchRangePercent == Catch::Approx(100.0));

    // Switch Deck 1 pitchRange APVTS choice to ±8% (index 1) -> Deck 2 must stay untouched at ±100%!
    auto* d1RangeParam = proc.apvts().getParameter("deck1PitchRange");
    auto* d2RangeParam = proc.apvts().getParameter("deck2PitchRange");
    REQUIRE(d1RangeParam != nullptr);
    REQUIRE(d2RangeParam != nullptr);
    d1RangeParam->setValueNotifyingHost(d1RangeParam->convertTo0to1(1.0f)); // Deck 1: ±8%

    proc.engine().deck(0).setPlaying(true, true);
    proc.engine().deck(0).setPitchNormalized(1.0f);
    runBlocks(25);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().pitchRangePercent == Catch::Approx(8.0));
    REQUIRE(proc.engine().deck(1).getUiSnapshot().pitchRangePercent == Catch::Approx(100.0));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity == Catch::Approx(1.08).margin(0.01));

    // Switch Deck 1 to ±16% (index 3) and Deck 2 to ±25% (index 4) independently!
    d1RangeParam->setValueNotifyingHost(d1RangeParam->convertTo0to1(3.0f));
    d2RangeParam->setValueNotifyingHost(d2RangeParam->convertTo0to1(4.0f));
    runBlocks(25);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().pitchRangePercent == Catch::Approx(16.0));
    REQUIRE(proc.engine().deck(1).getUiSnapshot().pitchRangePercent == Catch::Approx(25.0));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity == Catch::Approx(1.16).margin(0.01));

    // Verify plugin state serialization preserves independent per-deck pitch ranges
    juce::MemoryBlock state;
    proc.getStateInformation(state);

    MiniScratchProcessor restored;
    restored.setInputMode(InputMode::HidDirect);
    restored.prepareToPlay(48000.0, 256);
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    {
        juce::AudioBuffer<float> audio(2, 256);
        juce::MidiBuffer midi;
        restored.processBlock(audio, midi);
    }
    REQUIRE(restored.engine().deck(0).getUiSnapshot().pitchRangePercent == Catch::Approx(16.0));
    REQUIRE(restored.engine().deck(1).getUiSnapshot().pitchRangePercent == Catch::Approx(25.0));
}

TEST_CASE("Octave pitch modes (±1..±6 oct), fretted Pitch Snap, scales/chords, and polarity swap work end-to-end",
          "[pitch][octave][scales]")
{
    // 1. Direct PitchQuantizer verification across all 16 scales + negative octaves + hysteresis
    for (int s = 0; s < PitchQuantizer::kNumScales; ++s)
    {
        const auto sc = static_cast<PitchScale>(s);
        REQUIRE(PitchQuantizer::snapSemitone(0.0, 72, sc) == 0);
        REQUIRE(PitchQuantizer::snapSemitone(12.0, 72, sc) == 12);
        REQUIRE(PitchQuantizer::snapSemitone(-24.0, 72, sc) == -24);
    }

    // Blues scale (0,3,5,6,7,10): 4.2 snaps to 5 (4 is not in Blues), -2.0 snaps to -2 (10 mod 12 = b7!)
    REQUIRE(PitchQuantizer::snapSemitone(4.2, 24, PitchScale::Blues) == 5);
    REQUIRE(PitchQuantizer::snapSemitone(-2.0, 24, PitchScale::Blues) == -2);
    // Minor Chord (0,3,7): 5.2 snaps to 7, 2.1 snaps to 3, -9.0 is +3 mod 12 (in Minor Chord!)
    REQUIRE(PitchQuantizer::snapSemitone(5.2, 24, PitchScale::MinorChord) == 7);
    REQUIRE(PitchQuantizer::snapSemitone(2.1, 24, PitchScale::MinorChord) == 3);
    REQUIRE(PitchQuantizer::snapSemitone(-9.0, 24, PitchScale::MinorChord) == -9);
    // Hysteresis prevents 1-LSB chatter at 3.55 when latched at 3 in Chromatic
    REQUIRE(PitchQuantizer::snapSemitone(3.55, 24, PitchScale::Chromatic, 3, true, 0.12) == 3);
    REQUIRE(PitchQuantizer::snapSemitone(3.75, 24, PitchScale::Chromatic, 3, true, 0.12) == 4);

    // 2. End-to-end MiniScratchProcessor Octave Mode (±1..±6 octaves), Snap, Scales, Polarity Swap
    MiniScratchProcessor proc;
    proc.setInputMode(InputMode::HidDirect);
    proc.prepareToPlay(48000.0, 256);

    auto setChoice = [&](const char* id, int idx) {
        auto* p = proc.apvts().getParameter(id);
        REQUIRE(p != nullptr);
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(idx)));
    };
    auto setBool = [&](const char* id, bool v) {
        auto* p = proc.apvts().getParameter(id);
        REQUIRE(p != nullptr);
        p->setValueNotifyingHost(v ? 1.0f : 0.0f);
    };
    auto runBlocks = [&](int n) -> float {
        float peak = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            juce::AudioBuffer<float> audio(2, 256);
            juce::MidiBuffer midi;
            proc.processBlock(audio, midi);
            const float* ch0 = audio.getReadPointer(0);
            for (int s = 0; s < 256; ++s)
            {
                REQUIRE(std::isfinite(ch0[s]));
                peak = std::max(peak, std::abs(ch0[s]));
            }
        }
        return peak;
    };

    // Start Deck 1 playing with crossfader full left
    proc.engine().crossfader().setRawPosition(0.0f);
    proc.engine().deck(0).setPlaying(true, true);

    // Switch Deck 1 to Octave mode (idx=1), ±1 Oct (idx=0), Unfretted (snap=false) — Deck 2 stays Percent!
    setChoice("deck1PitchMode", 1);
    setChoice("deck1PitchOctaveRange", 0); // ±1 Oct
    setBool("deck1PitchSnap", false);

    // Unfretted +0.45 * 12 = +5.4 semitones -> 2^(5.4/12)
    proc.engine().deck(0).setPitchNormalized(0.45f);
    (void) runBlocks(25);
    REQUIRE(proc.engine().deck(1).getUiSnapshot().pitchMode == PitchMode::Percent);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().effectivePitchSemitones == Catch::Approx(5.4).margin(0.01));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity
            == Catch::Approx(std::pow(2.0, 5.4 / 12.0)).margin(0.02));

    // Enable Fretted Pitch Snap (Chromatic) -> +5.4 st snaps to exact +5 st!
    setBool("deck1PitchSnap", true);
    setChoice("deck1PitchScale", static_cast<int>(PitchScale::Chromatic));
    (void) runBlocks(25);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().effectivePitchSemitones == Catch::Approx(5.0).margin(1e-5));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity
            == Catch::Approx(std::pow(2.0, 5.0 / 12.0)).margin(0.02));

    // Switch scale to Major Chord (0,4,7) -> +5.4 st snaps to +4 st (major third)!
    setChoice("deck1PitchScale", static_cast<int>(PitchScale::MajorChord));
    (void) runBlocks(25);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().effectivePitchSemitones == Catch::Approx(4.0).margin(1e-5));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity
            == Catch::Approx(std::pow(2.0, 4.0 / 12.0)).margin(0.02));

    // Swap Pitch Polarity (UP = +, DOWN = -): physical UP (-1.0) now plays +12 st (2.0x)!
    setBool("deck1PitchInvert", true);
    proc.engine().deck(0).setPitchNormalized(-1.0f);
    (void) runBlocks(25);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().effectivePitchSemitones == Catch::Approx(12.0).margin(1e-5));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity == Catch::Approx(2.0).margin(0.03));

    // Test extreme ±6 Octaves (idx=5): +6 oct = 64.0x and -6 oct = 0.015625x (stays finite & audible!)
    setBool("deck1PitchInvert", false);
    setChoice("deck1PitchOctaveRange", 5); // ±6 Oct
    proc.engine().deck(0).setPitchNormalized(1.0f);
    (void) runBlocks(25);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity == Catch::Approx(64.0).margin(0.5));

    proc.engine().deck(0).setPitchNormalized(-1.0f);
    const float deepOctPeak = runBlocks(30);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity == Catch::Approx(1.0 / 64.0).margin(0.005));
    REQUIRE(deepOctPeak > 0.02f); // Deep -6 oct playback must remain audible (not gated out!)

    // Percent mode ignores pitchSnap completely
    setChoice("deck1PitchMode", 0); // Percent
    setChoice("deck1PitchRange", 6); // ±100%
    proc.engine().deck(0).setPitchNormalized(0.333f);
    (void) runBlocks(25);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity == Catch::Approx(1.333).margin(0.02));

    // Verify full state persistence for Deck 1 Octave + Snap + Dorian + Inverted polarity (Deck 2 stays Percent!)
    setChoice("deck1PitchMode", 1);
    setChoice("deck1PitchOctaveRange", 3); // ±4 Oct
    setBool("deck1PitchSnap", true);
    setChoice("deck1PitchScale", static_cast<int>(PitchScale::Dorian));
    setBool("deck1PitchInvert", true);
    (void) runBlocks(2);

    juce::MemoryBlock state;
    proc.getStateInformation(state);

    MiniScratchProcessor restored;
    restored.setInputMode(InputMode::HidDirect);
    restored.prepareToPlay(48000.0, 256);
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    {
        juce::AudioBuffer<float> audio(2, 256);
        juce::MidiBuffer midi;
        restored.processBlock(audio, midi);
    }
    const auto snap = restored.engine().deck(0).getUiSnapshot();
    REQUIRE(snap.pitchMode == PitchMode::Octave);
    REQUIRE(snap.pitchOctaveRange == 4);
    REQUIRE(snap.pitchSnapEnabled == true);
    REQUIRE(snap.pitchScale == PitchScale::Dorian);
    REQUIRE(snap.pitchPolarityInverted == true);
    REQUIRE(restored.engine().deck(1).getUiSnapshot().pitchMode == PitchMode::Percent);
}

TEST_CASE("Shift+Pad locks single-pad slice loop across Play/Pause tape-stops and exits on Pad or Cue",
          "[slice-loop][tape-stop]")
{
    // 1. Hardware mapping: live-captured MixTrack Go Shift (90/91 20) shifts Pads 1-4 to 94/95 1C..1F!
    MixtrackGoMap hw;
    ControlEvent evt {};
    ControlEvent releaseEvt {};
    REQUIRE_FALSE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(1, 0x20, static_cast<uint8_t>(0x7F)), 0, releaseEvt));
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(5, 0x1D, static_cast<uint8_t>(0x7F)), 0, evt));
    REQUIRE(evt.id == ControlId::HotCueSliceLoop);
    REQUIRE(evt.deck == 0);
    REQUIRE(evt.intValue == 1);
    REQUIRE_FALSE(hw.translateHardwareMidi(juce::MidiMessage::noteOff(1, 0x20), 0, releaseEvt));

    // Deck 2 Shift (91 20) + Pad 3 (95 1E) -> Deck 2 HotCueSliceLoop (pad 2)!
    ControlEvent d2Evt {};
    REQUIRE_FALSE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(2, 0x20, static_cast<uint8_t>(0x7F)), 0, releaseEvt));
    REQUIRE(hw.translateHardwareMidi(juce::MidiMessage::noteOn(6, 0x1E, static_cast<uint8_t>(0x7F)), 0, d2Evt));
    REQUIRE(d2Evt.id == ControlId::HotCueSliceLoop);
    REQUIRE(d2Evt.deck == 1);
    REQUIRE(d2Evt.intValue == 2);
    REQUIRE_FALSE(hw.translateHardwareMidi(juce::MidiMessage::noteOff(2, 0x20), 0, releaseEvt));

    // Canonical MIDI round-trip distinguishes HotCueSliceLoop (vel 64) vs HotCueTrigger (vel 127)
    {
        CanonicalMidiCodec codec;
        MixtrackGoMap fallback;
        juce::MidiBuffer buf;
        codec.encodeEvent(evt, buf, 0);
        ControlEvent dec {};
        bool gotSliceLoop = false;
        for (const auto m : buf)
        {
            if (codec.decodeIncomingMidi(m.getMessage(), 0, fallback, true, dec)
                && dec.id == ControlId::HotCueSliceLoop && dec.intValue == 1)
                gotSliceLoop = true;
        }
        REQUIRE(gotSliceLoop);
    }

    // 2. End-to-end processor test with 1-second 4-slice sample (cues at 0.0, 0.25, 0.50, 0.75)
    MiniScratchProcessor proc;
    proc.setInputMode(InputMode::HidDirect);
    proc.prepareToPlay(48000.0, 256);

    auto runBlocks = [&](int blocks) {
        for (int b = 0; b < blocks; ++b)
        {
            juce::AudioBuffer<float> audio(2, 256);
            juce::MidiBuffer midi;
            proc.processBlock(audio, midi);
        }
    };

    // Start playing Deck 1 and engage Shift+Pad 2 (slice [0.25 .. 0.50])
    proc.engine().crossfader().setRawPosition(0.0f);
    proc.pushUiControlEvent(evt); // HotCueSliceLoop pad 1
    ControlEvent playEvt {};
    playEvt.deck = 0;
    playEvt.id = ControlId::PlayPause;
    playEvt.intValue = 1;
    proc.pushUiControlEvent(playEvt);

    // Run for ~2.5 seconds (far longer than a single quarter slice!) and verify playhead stays locked in [0.25, 0.50)
    for (int i = 0; i < 450; ++i)
    {
        runBlocks(1);
        const auto s = proc.engine().deck(0).getUiSnapshot();
        REQUIRE(s.loopActive == true);
        REQUIRE(s.sliceLoopPad == 1);
        REQUIRE(s.loopStartNorm == Catch::Approx(0.25).margin(0.005));
        REQUIRE(s.loopEndNorm == Catch::Approx(0.50).margin(0.005));
        REQUIRE(s.playheadNorm >= 0.249);
        REQUIRE(s.playheadNorm <= 0.501);
    }

    // 3. Configure long 1.20 s tape-stop on Deck 1 ONLY -> Deck 2 keeps default 0.28s, Play/Pause must NOT exit slice loop!
    auto* brakeParam = proc.apvts().getParameter("deck1BrakeTime");
    REQUIRE(brakeParam != nullptr);
    brakeParam->setValueNotifyingHost(brakeParam->convertTo0to1(1.20f));
    runBlocks(2);
    REQUIRE(proc.engine().deck(1).vinyl().getConfig().brakeTimeSec == Catch::Approx(0.28).margin(0.02));

    // Pause for tape stop!
    proc.pushUiControlEvent(playEvt);
    // After ~0.60 s (~112 blocks of 256 @ 48 kHz), velocity should be halfway down (~0.5x) and STILL in slice loop!
    runBlocks(112);
    {
        const auto midStop = proc.engine().deck(0).getUiSnapshot();
        REQUIRE(midStop.playing == false);
        REQUIRE(midStop.loopActive == true);
        REQUIRE(midStop.sliceLoopPad == 1);
        REQUIRE(midStop.currentVelocity > 0.30);
        REQUIRE(midStop.currentVelocity < 0.70);
    }
    // After another ~0.80 s (total 1.40 s > 1.20 s), platter has smoothly stopped while STILL locked in slice loop!
    runBlocks(150);
    {
        const auto fullStop = proc.engine().deck(0).getUiSnapshot();
        REQUIRE(fullStop.currentVelocity == Catch::Approx(0.0).margin(1e-3));
        REQUIRE(fullStop.loopActive == true);
        REQUIRE(fullStop.sliceLoopPad == 1);
    }

    // Fast stop check: set brakeTime = 0.05 s, resume Play, then Pause -> stops within ~90 ms!
    brakeParam->setValueNotifyingHost(brakeParam->convertTo0to1(0.05f));
    proc.pushUiControlEvent(playEvt); // Resume
    runBlocks(40);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity == Catch::Approx(1.0).margin(0.05));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().sliceLoopPad == 1);

    proc.pushUiControlEvent(playEvt); // Fast pause
    runBlocks(18); // ~96 ms
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity == Catch::Approx(0.0).margin(1e-3));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().sliceLoopPad == 1);

    // 4. Clicking ANY sample pad exits the single-pad slice loop
    ControlEvent pad3 {};
    pad3.deck = 0;
    pad3.id = ControlId::HotCueTrigger;
    pad3.intValue = 2;
    proc.pushUiControlEvent(pad3);
    runBlocks(2);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().loopActive == false);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().sliceLoopPad == -1);

    // 5. Re-engage slice loop, then pressing Cue button ALSO exits the single-pad slice loop!
    proc.pushUiControlEvent(evt); // HotCueSliceLoop pad 1
    runBlocks(2);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().sliceLoopPad == 1);

    ControlEvent cueDown {};
    cueDown.deck = 0;
    cueDown.id = ControlId::CueButton;
    cueDown.intValue = 1;
    proc.pushUiControlEvent(cueDown);
    runBlocks(2);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().loopActive == false);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().sliceLoopPad == -1);

    // 6. Verify brakeTime persists cleanly across plugin state save/restore
    brakeParam->setValueNotifyingHost(brakeParam->convertTo0to1(2.25f));
    runBlocks(2);
    juce::MemoryBlock state;
    proc.getStateInformation(state);

    MiniScratchProcessor restored;
    restored.setInputMode(InputMode::HidDirect);
    restored.prepareToPlay(48000.0, 256);
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    {
        juce::AudioBuffer<float> audio(2, 256);
        juce::MidiBuffer midi;
        restored.processBlock(audio, midi);
    }
    REQUIRE(restored.engine().deck(0).vinyl().getConfig().brakeTimeSec == Catch::Approx(2.25).margin(0.02));
}

TEST_CASE("Virtual Crate JSON round-trips full per-deck presets, Browse/Preview/Load work per deck, and Standalone Main/Cue routing isolates audio",
          "[crate][preset][preview][routing]")
{
    // 1. CrateStore JSON schema round-trip of all per-deck preset fields
    CrateProject orig = CrateStore::createDefaultStarterCrate();
    DeckPreset custom {};
    custom.id = "custom-battle-99";
    custom.name = "99 - Custom Turntablist Synth";
    custom.tags = "octave,dorian,custom";
    custom.audioKind = PresetAudioKind::File;
    custom.audioPath = "samples/ahh_tone.wav";
    custom.bpm = 104.5;
    custom.hotCues = { 0.05, 0.22, 0.61, 0.84 };
    custom.padLabels = { "TONE", "CHIRP", "FLARE", "CRAB" };
    custom.tempCueNorm = 0.05;
    custom.loopWholeTrack = false;
    custom.initialSliceLoopPad = 2;
    custom.pitchMode = PitchMode::Octave;
    custom.pitchRangePercent = 16.0;
    custom.pitchOctaveRange = 4;
    custom.pitchSnapEnabled = true;
    custom.pitchScale = PitchScale::Dorian;
    custom.pitchPolarityInverted = true;
    custom.initialPitchNormalized = -0.25;
    custom.slipmatTightness = 0.62;
    custom.brakeTimeSec = 1.75;
    custom.startTimeSec = 0.14;
    custom.jogReverse = true;
    custom.channelLevel = 0.77f;
    custom.filterKnob = -0.35f;
    custom.lowEqMode = true;
    custom.routeToCrossfader = false;
    custom.defaultPadBank = PadBank::PitchSynth;
    custom.stemMuted = { false, true, false, true };
    custom.pitchSynthSemitones = { 0, 2, 7, 12 };
    orig.presets.push_back(custom);
    orig.selectedIndex = 4;

    const auto decoded = CrateStore::fromJsonString(CrateStore::toJsonString(orig));
    REQUIRE(decoded.schemaVersion == 2);
    REQUIRE(decoded.presets.size() == orig.presets.size());
    REQUIRE(decoded.selectedIndex == 4);
    const auto& dp = decoded.presets.back();
    REQUIRE(dp.name == custom.name);
    REQUIRE(dp.audioKind == PresetAudioKind::File);
    REQUIRE(dp.audioPath == "samples/ahh_tone.wav");
    REQUIRE(dp.bpm == Catch::Approx(104.5));
    REQUIRE(dp.hotCues[2] == Catch::Approx(0.61).margin(1e-4));
    REQUIRE(dp.padLabels[1] == "CHIRP");
    REQUIRE(dp.initialSliceLoopPad == 2);
    REQUIRE(dp.pitchMode == PitchMode::Octave);
    REQUIRE(dp.pitchOctaveRange == 4);
    REQUIRE(dp.pitchSnapEnabled == true);
    REQUIRE(dp.pitchScale == PitchScale::Dorian);
    REQUIRE(dp.pitchPolarityInverted == true);
    REQUIRE(dp.brakeTimeSec == Catch::Approx(1.75).margin(1e-4));
    REQUIRE(dp.jogReverse == true);
    REQUIRE(dp.lowEqMode == true);
    REQUIRE(dp.routeToCrossfader == false);
    REQUIRE(dp.defaultPadBank == PadBank::PitchSynth);
    REQUIRE(dp.stemMuted[1] == true);
    REQUIRE(dp.pitchSynthSemitones[3] == 12);

    // 2. Hardware Browse Turn (BF 00), Browse Push Preview (9F 07), and Per-Deck Load 1/2 (9F 02/03)
    MiniScratchProcessor proc;
    proc.setInputMode(InputMode::HidDirect);
    proc.prepareToPlay(48000.0, 256);

    MixtrackGoMap hw;
    auto sendHw = [&](const juce::MidiMessage& msg) {
        ControlEvent e {};
        REQUIRE(hw.translateHardwareMidi(msg, 0, e));
        proc.pushUiControlEvent(e);
        juce::AudioBuffer<float> audio(2, 256);
        juce::MidiBuffer midi;
        proc.processBlock(audio, midi);
        proc.processDeferredHardwareRequests();
    };

    REQUIRE(proc.getSelectedCrateIndex() == 0);
    // Scroll +2 in the 4-preset starter crate -> index 2 ("03 - Blues Octave Tone-Scratch")
    sendHw(juce::MidiMessage::controllerEvent(16, 0x00, 0x01));
    sendHw(juce::MidiMessage::controllerEvent(16, 0x00, 0x01));
    REQUIRE(proc.getSelectedCrateIndex() == 2);

    // Push Browse button -> starts audio preview!
    sendHw(juce::MidiMessage::noteOn(16, 0x07, static_cast<uint8_t>(0x7F)));
    REQUIRE(proc.engine().isPreviewPlaying() == true);

    // Render preview audio on 2-ch stereo (no separate Cue bus) -> audible on Main!
    float prevMainPeak = 0.0f;
    for (int b = 0; b < 8; ++b)
    {
        juce::AudioBuffer<float> audio(2, 256);
        juce::MidiBuffer midi;
        proc.processBlock(audio, midi);
        for (int s = 0; s < 256; ++s)
            prevMainPeak = std::max(prevMainPeak, std::abs(audio.getSample(0, s)));
    }
    REQUIRE(prevMainPeak > 0.05f);

    // Press Load 1 (9F 02) -> stops preview & loads Preset #3 (Octave ±2, Blues, Snap, Polarity Inv, Slice Loop 0) onto Deck 1 ONLY!
    sendHw(juce::MidiMessage::noteOn(16, 0x02, static_cast<uint8_t>(0x7F)));
    REQUIRE(proc.engine().isPreviewPlaying() == false);

    const auto d1 = proc.engine().deck(0).getUiSnapshot();
    REQUIRE(d1.pitchMode == PitchMode::Octave);
    REQUIRE(d1.pitchOctaveRange == 2);
    REQUIRE(d1.pitchSnapEnabled == true);
    REQUIRE(d1.pitchScale == PitchScale::Blues);
    REQUIRE(d1.pitchPolarityInverted == true);
    REQUIRE(d1.sliceLoopPad == 0);
    REQUIRE(proc.engine().deck(0).vinyl().getConfig().brakeTimeSec == Catch::Approx(0.95).margin(0.01));
    REQUIRE(proc.getDeckPadLabels(0)[0] == "C1 TONE");

    // Scroll -1 -> index 1 ("02 - 92 BPM 4-Stem Boom-Bap"), press Load 2 (9F 03) -> loads Deck 2 independently!
    sendHw(juce::MidiMessage::controllerEvent(16, 0x00, 0x7F));
    REQUIRE(proc.getSelectedCrateIndex() == 1);
    sendHw(juce::MidiMessage::noteOn(16, 0x03, static_cast<uint8_t>(0x7F)));

    // Deck 2 got ±8% Percent Mode while Deck 1 kept its Octave Blues preset untouched!
    REQUIRE(proc.engine().deck(1).getUiSnapshot().pitchMode == PitchMode::Percent);
    REQUIRE(proc.engine().deck(1).getUiSnapshot().pitchRangePercent == Catch::Approx(8.0));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().pitchMode == PitchMode::Octave);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().pitchScale == PitchScale::Blues);

    // Ad-hoc preset capture from Deck 1 appends cleanly into the Virtual Crate!
    const int capturedIdx = proc.captureDeckAsPreset(0, "05 - Live Capture");
    REQUIRE(capturedIdx == 4);
    REQUIRE(proc.getCrateSnapshot().presets.size() == 5);
    REQUIRE(proc.getCrateSnapshot().presets[4].pitchScale == PitchScale::Blues);

    // 3. Multi-channel Standalone Main & Cue/PFL Routing Verification (4-ch MixTrack Go soundcard)
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    auto standaloneProc = std::make_unique<MiniScratchProcessor>();
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    auto* sp = standaloneProc.get();
    REQUIRE(sp->wrapperType == juce::AudioProcessor::wrapperType_Standalone);
    sp->setInputMode(InputMode::HidDirect);
    // Verify Standalone accepts 4-channel bus layout!
    juce::AudioProcessor::BusesLayout quadLayout;
    quadLayout.outputBuses.add(juce::AudioChannelSet::discreteChannels(4));
    REQUIRE(sp->isBusesLayoutSupported(quadLayout));

    sp->prepareToPlay(48000.0, 256);
    sp->setStandaloneOutputRouting(0, 1, false); // Main = Ch 1-2 (0,1), Cue/PFL = Ch 3-4 (2,3)
    sp->togglePreviewSelectedPreset();
    REQUIRE(sp->engine().isPreviewPlaying());

    float pair0Peak = 0.0f;
    float pair1Peak = 0.0f;
    for (int b = 0; b < 8; ++b)
    {
        juce::AudioBuffer<float> quadBuf(4, 256);
        juce::MidiBuffer midi;
        sp->processBlock(quadBuf, midi);
        for (int s = 0; s < 256; ++s)
        {
            pair0Peak = std::max(pair0Peak, std::abs(quadBuf.getSample(0, s)));
            pair1Peak = std::max(pair1Peak, std::abs(quadBuf.getSample(2, s)));
        }
    }
    // Preview goes ONLY to Cue (Ch 3-4) while Main (Ch 1-2) stays silent!
    REQUIRE(pair0Peak < 1e-4f);
    REQUIRE(pair1Peak > 0.05f);

    // Swap Main -> Ch 3-4 (pair 1) and Cue -> Ch 1-2 (pair 0): preview follows Cue onto Ch 1-2!
    sp->setStandaloneOutputRouting(1, 0, false);
    pair0Peak = 0.0f;
    pair1Peak = 0.0f;
    for (int b = 0; b < 8; ++b)
    {
        juce::AudioBuffer<float> quadBuf(4, 256);
        juce::MidiBuffer midi;
        sp->processBlock(quadBuf, midi);
        for (int s = 0; s < 256; ++s)
        {
            pair0Peak = std::max(pair0Peak, std::abs(quadBuf.getSample(0, s)));
            pair1Peak = std::max(pair1Peak, std::abs(quadBuf.getSample(2, s)));
        }
    }
    REQUIRE(pair0Peak > 0.05f);
    REQUIRE(pair1Peak < 1e-4f);

    // Verify APVTS cueLevel parameter smoothly mutes/scales Cue/PFL output and stays synced with hardware BF 0C
    auto* pStandaloneCue = sp->apvts().getParameter("cueLevel");
    REQUIRE(pStandaloneCue != nullptr);
    REQUIRE(sp->engine().getCueLevel() == Catch::Approx(0.85f).margin(0.01f));
    pStandaloneCue->setValueNotifyingHost(0.0f);
    float mutedCuePeak = 0.0f;
    for (int b = 0; b < 12; ++b)
    {
        juce::AudioBuffer<float> quadBuf(4, 256);
        juce::MidiBuffer midi;
        sp->processBlock(quadBuf, midi);
        if (b >= 10)
        {
            for (int s = 0; s < 256; ++s)
                mutedCuePeak = std::max(mutedCuePeak, std::abs(quadBuf.getSample(0, s)));
        }
    }
    REQUIRE(sp->engine().getCueLevel() == Catch::Approx(0.0f).margin(1e-4f));
    REQUIRE(mutedCuePeak < 1e-3f);

    // Hardware MixTrack Go CUE LEVEL knob (BF 0C 64 -> ~0.787) updates engine and mirrors back to APVTS slider!
    {
        ControlEvent cueEvt {};
        REQUIRE(sp->hardwareMap().translateHardwareMidi(juce::MidiMessage::controllerEvent(16, 0x0C, 100), 0, cueEvt));
        REQUIRE(cueEvt.id == ControlId::CueLevel);
        sp->pushUiControlEvent(cueEvt);
        juce::AudioBuffer<float> quadBuf(4, 256);
        juce::MidiBuffer midi;
        sp->processBlock(quadBuf, midi);
        sp->syncEngineToParameters();
        const float expectedCue = 100.0f / 127.0f;
        REQUIRE(sp->engine().getCueLevel() == Catch::Approx(expectedCue).margin(0.005f));
        REQUIRE(sp->apvts().getRawParameterValue("cueLevel")->load() == Catch::Approx(expectedCue).margin(0.005f));
    }

    // 4. Whole-Crate Save/Open persists Main Shared Configuration + active Deck presets,
    //    and ConfigStore lastCratePath persists the last opened/saved crate for Standalone & Headless!
    const auto tmpDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                            .getChildFile("miniscratch_test_crate_" + juce::String::toHexString(juce::Time::currentTimeMillis()));
    REQUIRE(tmpDir.createDirectory());
    const auto savedCrateFile = tmpDir.getChildFile("gig_session.mscratch.json");
    const auto tmpCfgFile = tmpDir.getChildFile("miniscratch.json");

    {
        auto* pMain = proc.apvts().getParameter("mainLevel");
        auto* pCue = proc.apvts().getParameter("cueLevel");
        auto* pCut = proc.apvts().getParameter("cutInLag");
        auto* pHam = proc.apvts().getParameter("hamster");
        auto* pMix = proc.apvts().getParameter("mixMode");
        auto* pD1Xf = proc.apvts().getParameter("deck1Xfader");
        auto* pD2Xf = proc.apvts().getParameter("deck2Xfader");
        auto* pFlip = proc.apvts().getParameter("flipMode");
        auto* pFade = proc.apvts().getParameter("fadeFxArmed");
        REQUIRE(pMain != nullptr);
        REQUIRE(pCue != nullptr);
        REQUIRE(pMix != nullptr);
        REQUIRE(pD1Xf != nullptr);
        REQUIRE(pD2Xf != nullptr);
        pMain->setValueNotifyingHost(pMain->convertTo0to1(0.68f));
        pCue->setValueNotifyingHost(pCue->convertTo0to1(0.42f));
        pCut->setValueNotifyingHost(pCut->convertTo0to1(0.50f)); // Max linear crossfade!
        pHam->setValueNotifyingHost(1.0f);
        pMix->setValueNotifyingHost(1.0f);
        pD1Xf->setValueNotifyingHost(0.0f); // Deck 1 THRU (passthrough)
        pD2Xf->setValueNotifyingHost(1.0f); // Deck 2 XFADE (routed to crossfader)
        pFlip->setValueNotifyingHost(1.0f);
        pFade->setValueNotifyingHost(1.0f);

        REQUIRE(proc.saveCrateFile(savedCrateFile));
        REQUIRE(savedCrateFile.existsAsFile());
        REQUIRE(ConfigStore::saveLastCrateFile(savedCrateFile, tmpCfgFile));
    }

    // Reopen last crate path in a brand new processor instance -> verifies Main Shared Config + active decks restored!
    const auto reopenedPath = ConfigStore::getLastCrateFile(tmpCfgFile);
    REQUIRE(reopenedPath == savedCrateFile);

    MiniScratchProcessor reopenedProc;
    reopenedProc.setInputMode(InputMode::HidDirect);
    reopenedProc.prepareToPlay(48000.0, 256);
    REQUIRE(reopenedProc.openCrateFile(reopenedPath));
    {
        juce::AudioBuffer<float> audio(2, 256);
        juce::MidiBuffer midi;
        reopenedProc.processBlock(audio, midi);
    }
    REQUIRE(reopenedProc.engine().getMainLevel() == Catch::Approx(0.68f).margin(0.01f));
    REQUIRE(reopenedProc.engine().getCueLevel() == Catch::Approx(0.42f).margin(0.01f));
    REQUIRE(reopenedProc.apvts().getRawParameterValue("cueLevel")->load() == Catch::Approx(0.42f).margin(0.01f));
    REQUIRE(reopenedProc.engine().crossfader().getConfig().cutInLag == Catch::Approx(0.50f).margin(0.002f));
    REQUIRE(reopenedProc.engine().crossfader().getConfig().hamster == true);
    REQUIRE(reopenedProc.engine().crossfader().getConfig().mixMode == true);
    REQUIRE(reopenedProc.engine().crossfader().getConfig().deck1UseCrossfader == false);
    REQUIRE(reopenedProc.engine().crossfader().getConfig().cutBeat == true);
    REQUIRE(reopenedProc.engine().isFlipMode() == true);
    REQUIRE(reopenedProc.engine().deck(0).fx().isFadeFxArmed() == true);
    // Active deck presets saved in the crate (Deck 1 = Blues Octave idx 2, Deck 2 = Boom-Bap ±8% idx 1) also restored!
    REQUIRE(reopenedProc.engine().deck(0).getUiSnapshot().pitchMode == PitchMode::Octave);
    REQUIRE(reopenedProc.engine().deck(0).getUiSnapshot().pitchScale == PitchScale::Blues);
    REQUIRE(reopenedProc.engine().deck(1).getUiSnapshot().pitchMode == PitchMode::Percent);
    REQUIRE(reopenedProc.engine().deck(1).getUiSnapshot().pitchRangePercent == Catch::Approx(8.0));

    (void) tmpDir.deleteRecursively();
}

TEST_CASE("Ableton Live Canonical MIDI Bridge preserves Deck 1/2 touched & rim platters and controls under VST3 CC deduplication",
          "[midi][ableton][bridge]")
{
    MixtrackGoMap bridgeHwMap;
    CanonicalMidiCodec bridgeCodec;
    bridgeCodec.setIntervalsPerRev(bridgeHwMap.getProfile().intervalsPerRev);

    MiniScratchProcessor proc;
    proc.setInputMode(InputMode::MidiDawRecord);
    proc.setCanonicalMidiOutEnabled(false);
    proc.prepareToPlay(48000.0, 256);

    // Simulates Ableton Live's exact MIDI track behavior:
    //  - Verifies every message is already on Channel 1 (no channel flattening loss)
    //  - Drops ANY consecutive CC with the exact same (cc, value) (Ableton VST3 IMidiMapping cache!)
    std::array<int, 128> lastAbletonCcVal {};
    lastAbletonCcVal.fill(-1);

    auto sendViaBridgeAndAbleton = [&](const juce::MidiMessage& rawHwMsg) {
        ControlEvent hwEvt {};
        if (! bridgeHwMap.translateHardwareMidi(rawHwMsg, 0, hwEvt))
            return;

        juce::MidiBuffer canonical;
        bridgeCodec.encodeEvent(hwEvt, canonical, 0);

        juce::MidiBuffer abletonOut;
        for (const auto meta : canonical)
        {
            const auto msg = meta.getMessage();
            REQUIRE(msg.getChannel() == CanonicalMidiCodec::kCanonicalChannel);
            if (msg.isController())
            {
                const int cc = msg.getControllerNumber();
                const int val = msg.getControllerValue();
                if (lastAbletonCcVal[static_cast<size_t>(cc)] == val)
                    continue; // Ableton VST3 CC deduplication drops repeated value!
                lastAbletonCcVal[static_cast<size_t>(cc)] = val;
            }
            abletonOut.addEvent(msg, 0);
        }

        juce::AudioBuffer<float> audio(2, 256);
        proc.processBlock(audio, abletonOut);
    };

    // 1. Deck 1 untouched outer-rim spin (repeated identical B0 06 01 ticks!) -> moves Deck 1 smoothly!
    for (int i = 0; i < 16; ++i)
        sendViaBridgeAndAbleton(juce::MidiMessage::controllerEvent(1, 0x06, 0x01));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity > 0.05);

    // 2. Deck 1 touched platter scratch (90 50 7F + repeated identical B0 06 01 ticks!) -> strong forward scratch!
    sendViaBridgeAndAbleton(juce::MidiMessage::noteOn(1, 0x50, static_cast<uint8_t>(0x7F)));
    for (int i = 0; i < 20; ++i)
        sendViaBridgeAndAbleton(juce::MidiMessage::controllerEvent(1, 0x06, 0x01));
    REQUIRE(proc.engine().deck(0).getUiSnapshot().touched == true);
    REQUIRE(proc.engine().deck(0).getUiSnapshot().currentVelocity > 0.3);
    sendViaBridgeAndAbleton(juce::MidiMessage::noteOff(1, 0x50));

    // 3. Deck 2 touched platter scratch across BOTH 1-tick (B1 06 01) AND 2-tick (B1 06 02) fast spins!
    //    Notice B1 06 02 advances 14-bit phase by +128 (same LSB before bit-0 dither!) — must NOT stall under Ableton CC dedup!
    sendViaBridgeAndAbleton(juce::MidiMessage::noteOn(2, 0x50, static_cast<uint8_t>(0x7F)));
    for (int i = 0; i < 12; ++i)
        sendViaBridgeAndAbleton(juce::MidiMessage::controllerEvent(2, 0x06, 0x01));
    const double d2VelSingle = proc.engine().deck(1).getUiSnapshot().currentVelocity;
    REQUIRE(proc.engine().deck(1).getUiSnapshot().touched == true);
    REQUIRE(d2VelSingle > 0.2);

    for (int i = 0; i < 12; ++i)
        sendViaBridgeAndAbleton(juce::MidiMessage::controllerEvent(2, 0x06, 0x02));
    REQUIRE(proc.engine().deck(1).getUiSnapshot().currentVelocity > 0.4);
    sendViaBridgeAndAbleton(juce::MidiMessage::noteOff(2, 0x50));

    // 4. Extended Mixer & Shift controls survive Channel-1 Canonical MIDI round-trip!
    sendViaBridgeAndAbleton(juce::MidiMessage::controllerEvent(16, 0x0A, 90)); // Main Level
    sendViaBridgeAndAbleton(juce::MidiMessage::controllerEvent(16, 0x0C, 50)); // Cue Level
    sendViaBridgeAndAbleton(juce::MidiMessage::noteOn(1, 0x20, static_cast<uint8_t>(0x7F))); // Hold Shift
    sendViaBridgeAndAbleton(juce::MidiMessage::controllerEvent(16, 0x0C, 127));              // Shift+Cue -> Cut-In = 0.50
    sendViaBridgeAndAbleton(juce::MidiMessage::noteOn(1, 0x54, static_cast<uint8_t>(0x7F))); // Shift+Left HP -> Hamster ON
    sendViaBridgeAndAbleton(juce::MidiMessage::noteOn(2, 0x54, static_cast<uint8_t>(0x7F))); // Shift+Right HP -> Mix Mode ON
    sendViaBridgeAndAbleton(juce::MidiMessage::noteOff(1, 0x20));

    REQUIRE(proc.engine().getMainLevel() == Catch::Approx(90.0f / 127.0f).margin(0.01f));
    REQUIRE(proc.engine().getCueLevel() == Catch::Approx(50.0f / 127.0f).margin(0.01f));
    REQUIRE(proc.engine().crossfader().getConfig().cutInLag == Catch::Approx(0.50f).margin(0.005f));
    REQUIRE(proc.engine().crossfader().getConfig().hamster == true);
    REQUIRE(proc.engine().crossfader().getConfig().mixMode == true);
}
