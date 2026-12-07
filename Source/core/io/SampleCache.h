// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

#include <array>
#include <memory>
#include <vector>

namespace miniscratch
{

// Immutable decoded audio sample (held via std::shared_ptr and swapped atomically onto RT decks).
struct LoadedSample
{
    juce::String name;
    juce::File sourceFile;
    double sampleRate { 48000.0 };
    double bpm { 92.0 };
    int numSamples { 0 };

    // Master stereo buffer (always valid when numSamples > 0)
    juce::AudioBuffer<float> master;

    // Optional true 4-stem buffers (Vocals, Drums, Bass, Melody)
    bool hasFourStems { false };
    std::array<juce::AudioBuffer<float>, 4> stems;

    // Precomputed hot-cue defaults (normalized 0.0 .. 1.0, < 0 = unset)
    std::array<double, 4> defaultHotCues { 0.0, 0.25, 0.5, 0.75 };

    // Precomputed low/mid/high RGB waveform peaks (256 bins) for zero-alloc UI rendering
    static constexpr size_t kOverviewBins = 256;
    std::array<float, kOverviewBins> peakAmp {};
    std::array<float, kOverviewBins> lowEnergy {};
    std::array<float, kOverviewBins> highEnergy {};
};

// Loads WAV/AIFF/MP3/FLAC/OGG files, 4-WAV stem packs, and synthesizes
// built-in out-of-the-box skipless scratch & 4-stem looper starter buffers.
class SampleCache
{
public:
    SampleCache();

    // Load a single audio file OR a folder containing {vocals,drums,bass,other/melody}.wav
    [[nodiscard]] std::shared_ptr<const LoadedSample> loadFromFile(const juce::File& fileOrDir);

    // Built-in starter battle assets so MiniScratch works out of the box with zero external files!
    [[nodiscard]] static std::shared_ptr<const LoadedSample> createStarterScratchSentence(double sampleRate = 48000.0);
    [[nodiscard]] static std::shared_ptr<const LoadedSample> createStarterBoomBapLooper(double sampleRate = 48000.0,
                                                                                        double bpm = 92.0);

    static void computeOverview(LoadedSample& sample);

private:
    juce::AudioFormatManager formatManager_;
};

} // namespace miniscratch
