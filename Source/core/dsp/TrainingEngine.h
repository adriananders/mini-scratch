// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace miniscratch
{

// Shinobi-inspired Training Mode:
// - PFL-only BPM Metronome Click synthesizer (never leaks to Main PA output!)
// - Classic scratch pattern templates (Chirp, 2-Click Flare, Crab, Orbit)
// - Lock-free Platter + Fader telemetry ring buffer for 60fps UI visualizers
class TrainingEngine
{
public:
    enum class ScratchPattern : uint8_t
    {
        Chirp = 0,
        TwoClickFlare = 1,
        Crab = 2,
        Orbit = 3
    };

    struct TelemetrySample
    {
        float platterVelocity { 0.0f }; // Normalized [-2..+2]
        float faderGainDeck1 { 1.0f };  // [0..1]
        float beatPhase01 { 0.0f };     // [0..1] across 4-beat bar
    };

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    void setMetronomeEnabled(bool enabled) noexcept { metronomeEnabled_.store(enabled, std::memory_order_relaxed); }
    [[nodiscard]] bool isMetronomeEnabled() const noexcept { return metronomeEnabled_.load(std::memory_order_relaxed); }

    void setBpm(double bpm) noexcept;
    [[nodiscard]] double getBpm() const noexcept { return bpm_; }

    void setPattern(ScratchPattern p) noexcept { pattern_.store(static_cast<uint8_t>(p), std::memory_order_relaxed); }
    [[nodiscard]] ScratchPattern getPattern() const noexcept
    {
        return static_cast<ScratchPattern>(pattern_.load(std::memory_order_relaxed));
    }

    // Generate one sample of PFL metronome click AND record downsampled telemetry (~120 Hz)
    [[nodiscard]] float processSampleAndTelemetry(float deck1Vel, float deck1FaderGain) noexcept;

    // UI thread snapshot reader (lock-free)
    static constexpr size_t kTelemetrySize = 256;
    void copyTelemetryHistory(std::array<TelemetrySample, kTelemetrySize>& dest) const noexcept;
    [[nodiscard]] float getCurrentBeatPhase01() const noexcept
    {
        return barPhase01_.load(std::memory_order_relaxed);
    }

private:
    double sampleRate_ { 48000.0 };
    double bpm_ { 92.0 };
    double beatSampleCounter_ { 0.0 };
    int beatInBar_ { 0 };
    int clickSamplesRemaining_ { 0 };
    double clickPhase_ { 0.0 };
    bool isDownbeatClick_ { true };

    int telemetryDivider_ { 400 };
    int telemetryCounter_ { 0 };

    std::atomic<bool> metronomeEnabled_ { false };
    std::atomic<uint8_t> pattern_ { 0 };
    std::atomic<float> barPhase01_ { 0.0f };

    std::array<TelemetrySample, kTelemetrySize> ring_ {};
    std::atomic<size_t> ringWrite_ { 0 };
};

} // namespace miniscratch
