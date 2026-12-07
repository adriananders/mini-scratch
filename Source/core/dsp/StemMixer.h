// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../controller/ControlEvent.h"

#include <array>

namespace miniscratch
{

// Real-time 4-Stem Mixer powering Mixtrack Go's Acapella, Instrumental, and Stems Pad Mode.
// Supports both true 4-stem buffers (Vocals, Drums, Bass, Melody) AND an automatic
// zero-latency Mid-Side + Bandpass Vocal Isolator fallback when playing plain stereo tracks.
class StemMixer
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    void setStemGain(StemIndex stem, float gain01) noexcept;
    void toggleStemMute(StemIndex stem) noexcept;
    void soloStem(StemIndex stem) noexcept;
    void setStemMuted(StemIndex stem, bool muted) noexcept;
    void clearAllMutes() noexcept;

    // Dedicated Mixtrack Go top-panel hardware buttons
    void toggleAcapella() noexcept;
    void toggleInstrumental() noexcept;
    void setAcapella(bool active) noexcept;
    void setInstrumental(bool active) noexcept;

    [[nodiscard]] bool isAcapellaActive() const noexcept { return acapellaActive_; }
    [[nodiscard]] bool isInstrumentalActive() const noexcept { return instrumentalActive_; }
    [[nodiscard]] bool isStemMuted(StemIndex stem) const noexcept;
    [[nodiscard]] float getEffectiveStemGain(StemIndex stem) const noexcept;

    // True 4-stem mixing path (zero allocations)
    void processFourStems(const std::array<float, 4>& stemL,
                          const std::array<float, 4>& stemR,
                          float& outL,
                          float& outR) noexcept;

    // Zero-latency Mid-Side + Crossover fallback for standard stereo WAV/MP3
    void processStereoFallback(float inL, float inR, float& outL, float& outR) noexcept;

private:
    double sampleRate_ { 48000.0 };
    std::array<float, 4> gains_ { 1.0f, 1.0f, 1.0f, 1.0f };
    std::array<bool, 4> muted_ { false, false, false, false };
    std::array<float, 4> smoothGains_ { 1.0f, 1.0f, 1.0f, 1.0f };
    bool acapellaActive_ { false };
    bool instrumentalActive_ { false };

    // Crossover states for zero-latency stereo vocal/bass/highs isolation
    float lowCoeff_ { 0.03f };
    float highCoeff_ { 0.35f };
    float lpMid_ { 0.0f };
    float hpMid_ { 0.0f };
    float lpSide_ { 0.0f };
    float gainSmoothCoeff_ { 0.02f };
};

} // namespace miniscratch
