// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../controller/ControlEvent.h"
#include "../dsp/BattleCrossfader.h"
#include "../dsp/BattleFXRack.h"
#include "../dsp/PitchQuantizer.h"
#include "SampleCache.h"

#include <juce_core/juce_core.h>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace miniscratch
{

class ScratchDeck;
class ScratchEngine;

enum class PresetAudioKind : uint8_t
{
    File = 0,
    BuiltinScratch = 1,
    BuiltinLooper = 2
};

// Complete per-deck Scratch Preset (audio source + cue points + pitch/octave/scale + vinyl + mixer/FX/stems).
// Portable across macOS, Windows, iOS/iPadOS, and headless Raspberry Pi (`miniscratchd`).
struct DeckPreset
{
    juce::String id { "preset-1" };
    juce::String name { "New Scratch Preset" };
    juce::String tags { "scratch" };

    // Audio Source
    PresetAudioKind audioKind { PresetAudioKind::BuiltinScratch };
    juce::String audioPath {}; // Relative to crate dir (preferred) or absolute
    double bpm { 92.0 };

    // Cue Points & Slice Looping
    std::array<double, 4> hotCues { 0.0, 0.25, 0.5, 0.75 };
    std::array<juce::String, 4> padLabels { "C1 AHH", "C2 FRESH", "C3 BEEP", "C4 YEAH" };
    double tempCueNorm { 0.0 };
    bool loopWholeTrack { true };
    int initialSliceLoopPad { -1 }; // -1 = none, 0..3 = auto-engage single-pad slice loop on load

    // Pitch & Musical Turntablism Configuration
    PitchMode pitchMode { PitchMode::Percent };
    double pitchRangePercent { 100.0 };
    int pitchOctaveRange { 2 }; // ±1 .. ±6 octaves
    bool pitchSnapEnabled { false };
    PitchScale pitchScale { PitchScale::Chromatic };
    bool pitchPolarityInverted { false };
    double initialPitchNormalized { 0.0 };

    // Vinyl / Turntable Physics
    double slipmatTightness { 0.85 };
    double brakeTimeSec { 0.28 };
    double startTimeSec { 0.09 };
    bool jogReverse { false };

    // Mixer, Filter, Stems & Pad Bank
    float channelLevel { 0.9f };
    float filterKnob { 0.0f };
    bool lowEqMode { false };
    bool routeToCrossfader { true }; // true = XFADE (faded/cut by crossfader), false = THRU (always audible)
    PadBank defaultPadBank { PadBank::HotCues };
    std::array<bool, 4> stemMuted { false, false, false, false };
    bool acapella { false };
    bool instrumental { false };
    std::array<int, 4> pitchSynthSemitones { 0, 3, 5, 7 };
};

// Shared / Main Battle Mixer configuration saved alongside the Virtual Crate presets
// (crossfader, main/cue levels, flip mode, Fade FX, topology, BPM) so Standalone & Headless
// rigs reopen the entire console setup in one portable `.mscratch.json` file.
struct SharedConsoleConfig
{
    float mainLevel { 0.9f };
    float cueLevel { 0.85f };
    float cutInLag { 0.015f };
    float calMin { 0.01f };
    float calMax { 0.99f };
    BattleCrossfader::CurveMode curveMode { BattleCrossfader::CurveMode::BattleCut };
    bool hamster { false };
    bool mixMode { false };
    bool deck1UseCrossfader { true };
    bool cutBeat { false };
    bool faderStart { false };

    bool flipMode { false };
    bool fadeFxArmed { false };
    BattleFXRack::FadeFxPreset fadeFxPreset { BattleFXRack::FadeFxPreset::EchoOut };
    DeckTopology topology { DeckTopology::PortablismSplit };
    double hostBpm { 92.0 };
};

// Ordered Virtual Crate Project (`.mscratch.json`):
// Hardware Browse Wheel navigation strictly scrolls through `presets` in this crate.
struct CrateProject
{
    int schemaVersion { 2 };
    juce::String name { "Default Battle Crate" };
    int selectedIndex { 0 };
    std::array<int, 2> activeDeckPresets { 0, 1 };
    bool hasSharedConfig { false };
    SharedConsoleConfig sharedConfig {};
    std::vector<DeckPreset> presets {};
};

class CrateStore
{
public:
    static constexpr const char* kDefaultCrateFileName = "default_crate.mscratch.json";

    [[nodiscard]] static CrateProject createDefaultStarterCrate();

    [[nodiscard]] static juce::String toJsonString(const CrateProject& project);
    [[nodiscard]] static CrateProject fromJsonString(const juce::String& jsonText);

    [[nodiscard]] static bool saveToFile(const juce::File& file, const CrateProject& project);
    [[nodiscard]] static CrateProject loadFromFile(const juce::File& file);

    [[nodiscard]] static juce::File resolveAudioFile(const DeckPreset& preset, const juce::File& crateDir);
    [[nodiscard]] static juce::String makePortableAudioPath(const juce::File& audioFile, const juce::File& crateDir);

    // Resolve and decode the preset's audio sample (built-in generator or external file/stems folder)
    [[nodiscard]] static std::shared_ptr<const LoadedSample> resolvePresetSample(
        const DeckPreset& preset,
        const juce::File& crateDir,
        SampleCache& cache,
        double sampleRate);

    // Snapshot a live deck's complete configuration & cues into a DeckPreset
    [[nodiscard]] static DeckPreset captureFromDeck(const ScratchDeck& deck,
                                                    const juce::File& loadedFile,
                                                    const std::array<juce::String, 4>& padLabels,
                                                    const juce::File& crateDir,
                                                    const juce::String& presetName,
                                                    bool routeToCrossfader = true);

    // Snapshot / restore shared Main Mixer & Console settings on ScratchEngine
    [[nodiscard]] static SharedConsoleConfig captureSharedConfig(const ScratchEngine& engine) noexcept;
    static void applySharedConfig(ScratchEngine& engine, const SharedConsoleConfig& cfg) noexcept;

    // Helpers for enum <-> string serialization
    [[nodiscard]] static juce::String padBankToString(PadBank bank);
    [[nodiscard]] static PadBank padBankFromString(const juce::String& s) noexcept;
    [[nodiscard]] static juce::String pitchScaleToString(PitchScale scale);
    [[nodiscard]] static PitchScale pitchScaleFromString(const juce::String& s) noexcept;
};

} // namespace miniscratch
