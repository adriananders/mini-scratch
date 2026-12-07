// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace miniscratch
{

// Real-time zero-allocation Battle FX rack per deck + Fade FX transition processor.
// Covers:
// - Mixtrack Go Filter / Low-EQ knob (ZDF State-Variable Color Filter or Low-Shelf Bass Cut)
// - Pad FX GO: P1 Transformer Gate (manual or 1/16 BPM chopper), P2 Dub Echo 1/2,
//   P3 Vinyl Brake (signals deck motor), P4 Lo-Fi Vinyl Crackle
// - Fade FX: Crossfader-driven Echo-Out, HPF Wash, Gate Roll, Vinyl Brake
class BattleFXRack
{
public:
    enum class FadeFxPreset : uint8_t
    {
        EchoOut = 0,
        HpfWash = 1,
        GateRoll = 2,
        BrakeSweep = 3
    };

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    void setBpm(double bpm) noexcept;

    // Bipolar Filter / Low EQ knob (-1.0 .. 0.0 bypass .. +1.0)
    void setFilterKnob(float valueMinus1To1) noexcept;
    void setLowEqMode(bool lowEqMode) noexcept { lowEqMode_.store(lowEqMode, std::memory_order_relaxed); }
    [[nodiscard]] bool isLowEqMode() const noexcept { return lowEqMode_.load(std::memory_order_relaxed); }
    [[nodiscard]] float getFilterKnob() const noexcept { return filterKnob_.load(std::memory_order_relaxed); }

    // Pad FX GO gates (0=Transformer, 1=DubEcho, 2=Brake, 3=Crackle/LoFi)
    void setTransformerGate(bool pressed, bool bpmChopperMode = false) noexcept;
    void setDubEcho(bool active, bool echoOutMode = false) noexcept;
    void setLofiCrackle(bool active) noexcept { lofiActive_ = active; }

    // Fade FX crossfader-driven intensity [0.0 .. 1.0]
    void setFadeFxArmed(bool armed) noexcept { fadeFxArmed_.store(armed, std::memory_order_relaxed); }
    [[nodiscard]] bool isFadeFxArmed() const noexcept { return fadeFxArmed_.load(std::memory_order_relaxed); }
    void cycleFadeFxPreset() noexcept;
    void setFadeFxPreset(FadeFxPreset preset) noexcept { fadeFxPreset_ = preset; }
    [[nodiscard]] FadeFxPreset getFadeFxPreset() const noexcept { return fadeFxPreset_; }
    void setFadeFxSweepAmount(float amount01) noexcept;

    [[nodiscard]] bool isTransformerActive() const noexcept { return transformerPressed_; }
    [[nodiscard]] bool isDubEchoActive() const noexcept { return dubEchoActive_; }
    [[nodiscard]] bool isLofiActive() const noexcept { return lofiActive_; }

    // Process one stereo audio frame completely lock-free & allocation-free
    void processSample(float& ioL, float& ioR) noexcept;

private:
    void processColorFilter(float& ioL, float& ioR, bool fadeArmed, bool lowEq) noexcept;
    void processLofiCrackle(float& ioL, float& ioR) noexcept;
    void processTransformerGate(float& ioL, float& ioR, bool fadeArmed) noexcept;
    void processDubEcho(float& ioL, float& ioR, bool fadeArmed) noexcept;

    static constexpr size_t kMaxDelaySamples = 96000; // 2.0 sec @ 48 kHz (fixed pre-allocated buffer)

    double sampleRate_ { 48000.0 };
    double bpm_ { 92.0 };

    // Filter / Low EQ state (ZDF TPT State-Variable Filter)
    std::atomic<float> filterKnob_ { 0.0f };
    float smoothFilter_ { 0.0f };
    std::atomic<bool> lowEqMode_ { false };
    float svfIc1L_ { 0.0f };
    float svfIc2L_ { 0.0f };
    float svfIc1R_ { 0.0f };
    float svfIc2R_ { 0.0f };

    // Transformer gate state
    bool transformerPressed_ { false };
    bool transformerBpmMode_ { false };
    double chopperPhase_ { 0.0 };
    float gateGain_ { 1.0f };

    // Dub Echo state (fixed-size stereo ring buffer)
    bool dubEchoActive_ { false };
    bool echoOutMode_ { false };
    std::array<float, kMaxDelaySamples> delayL_ {};
    std::array<float, kMaxDelaySamples> delayR_ {};
    size_t delayWritePos_ { 0 };
    float echoLpL_ { 0.0f };
    float echoLpR_ { 0.0f };
    float echoSendSmooth_ { 0.0f };

    // Lo-Fi Vinyl Crackle state (deterministic xorshift32)
    bool lofiActive_ { false };
    uint32_t rngState_ { 0x13579BDFu };

    // Fade FX state
    std::atomic<bool> fadeFxArmed_ { false };
    FadeFxPreset fadeFxPreset_ { FadeFxPreset::EchoOut };
    float fadeFxAmount_ { 0.0f };
};

} // namespace miniscratch
