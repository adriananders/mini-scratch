// SPDX-License-Identifier: GPL-3.0-or-later
#include "BattleFXRack.h"

#include <algorithm>
#include <cmath>

namespace miniscratch
{

namespace
{
constexpr double kPi = 3.14159265358979323846;
} // namespace

void BattleFXRack::prepare(double sampleRate) noexcept
{
    sampleRate_ = std::max(8000.0, sampleRate);
    reset();
}

void BattleFXRack::reset() noexcept
{
    smoothFilter_ = filterKnob_.load(std::memory_order_relaxed);
    svfIc1L_ = svfIc2L_ = svfIc1R_ = svfIc2R_ = 0.0f;
    chopperPhase_ = 0.0;
    gateGain_ = 1.0f;
    delayL_.fill(0.0f);
    delayR_.fill(0.0f);
    delayWritePos_ = 0;
    echoLpL_ = echoLpR_ = 0.0f;
    echoSendSmooth_ = 0.0f;
    rngState_ = 0x13579BDFu;
}

void BattleFXRack::setBpm(double bpm) noexcept
{
    bpm_ = std::clamp(bpm, 40.0, 220.0);
}

void BattleFXRack::setFilterKnob(float valueMinus1To1) noexcept
{
    filterKnob_.store(std::clamp(valueMinus1To1, -1.0f, 1.0f), std::memory_order_relaxed);
}

void BattleFXRack::setTransformerGate(bool pressed, bool bpmChopperMode) noexcept
{
    transformerPressed_ = pressed;
    transformerBpmMode_ = bpmChopperMode;
    if (! pressed)
        chopperPhase_ = 0.0;
}

void BattleFXRack::setDubEcho(bool active, bool echoOutMode) noexcept
{
    dubEchoActive_ = active;
    echoOutMode_ = echoOutMode;
}

void BattleFXRack::cycleFadeFxPreset() noexcept
{
    const auto next = (static_cast<uint8_t>(fadeFxPreset_) + 1u) % 4u;
    fadeFxPreset_ = static_cast<FadeFxPreset>(next);
}

void BattleFXRack::setFadeFxSweepAmount(float amount01) noexcept
{
    fadeFxAmount_ = std::clamp(amount01, 0.0f, 1.0f);
}

void BattleFXRack::processColorFilter(float& ioL, float& ioR, bool fadeArmed, bool lowEq) noexcept
{
    // Bipolar Color Filter / Low-EQ + Fade FX HPF Wash (zipper-free & click-free across center detent!)
    float targetFilter = filterKnob_.load(std::memory_order_relaxed);
    if (fadeArmed && fadeFxPreset_ == FadeFxPreset::HpfWash && fadeFxAmount_ > 0.02f)
        targetFilter = std::max(targetFilter, fadeFxAmount_ * 0.85f);

    smoothFilter_ += (targetFilter - smoothFilter_) * 0.008f;
    const float effectiveFilter = smoothFilter_;
    const float mag = std::abs(effectiveFilter);

    if (mag <= 0.005f)
    {
        svfIc1L_ = svfIc2L_ = svfIc1R_ = svfIc2R_ = 0.0f;
        return;
    }

    const float wetMix = std::clamp((mag - 0.005f) / 0.045f, 0.0f, 1.0f);
    if (lowEq)
    {
        // Low-shelf EQ around 240 Hz: left cuts sub-bass (-inf), right gently boosts bass (+6 dB)
        const double g = std::tan(kPi * 240.0 / sampleRate_);
        const float k = 1.25f;
        const float a1 = static_cast<float>(1.0 / (1.0 + g * (g + k)));
        const float a2 = static_cast<float>(g * a1);
        const float a3 = static_cast<float>(g * a2);

        auto applyLowEq = [&](float x, float& ic1, float& ic2) noexcept -> float {
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            if (effectiveFilter < 0.0f)
            {
                const float hp = x - k * v1 - v2;
                return x * (1.0f - mag) + hp * mag;
            }
            return x + v2 * (mag * 0.85f);
        };
        ioL = applyLowEq(ioL, svfIc1L_, svfIc2L_);
        ioR = applyLowEq(ioR, svfIc1R_, svfIc2R_);
        return;
    }

    // Classic DJ Bipolar ZDF SVF: < 0 = LPF (18 kHz -> 80 Hz), > 0 = HPF (50 Hz -> 10 kHz)
    const bool isHpf = (effectiveFilter > 0.0f);
    const double freq = isHpf
                            ? (50.0 * std::pow(200.0, static_cast<double>(mag)))
                            : (18000.0 * std::pow(80.0 / 18000.0, static_cast<double>(mag)));
    const double clampedFreq = std::clamp(freq, 40.0, sampleRate_ * 0.44);
    const double g = std::tan(kPi * clampedFreq / sampleRate_);
    const float k = 1.414f - 0.614f * wetMix;
    const float a1 = static_cast<float>(1.0 / (1.0 + g * (g + k)));
    const float a2 = static_cast<float>(g * a1);
    const float a3 = static_cast<float>(g * a2);

    auto runSvf = [&](float x, float& ic1, float& ic2) noexcept -> float {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        const float wet = isHpf ? (x - k * v1 - v2) : v2;
        return x * (1.0f - wetMix) + wet * wetMix;
    };
    ioL = runSvf(ioL, svfIc1L_, svfIc2L_);
    ioR = runSvf(ioR, svfIc1R_, svfIc2R_);
}

void BattleFXRack::processLofiCrackle(float& ioL, float& ioR) noexcept
{
    if (! lofiActive_)
        return;

    rngState_ ^= rngState_ << 13u;
    rngState_ ^= rngState_ >> 17u;
    rngState_ ^= rngState_ << 5u;
    const float u = static_cast<float>(rngState_ & 0xFFFFu) / 65535.0f;
    const float pop = (u > 0.9985f) ? ((u - 0.9985f) * 80.0f) : 0.0f;
    const float hiss = (u - 0.5f) * 0.008f;
    ioL += hiss + pop;
    ioR += hiss - pop * 0.7f;
}

void BattleFXRack::processTransformerGate(float& ioL, float& ioR, bool fadeArmed) noexcept
{
    float targetGate = 1.0f;
    const bool fadeGate = (fadeArmed && fadeFxPreset_ == FadeFxPreset::GateRoll && fadeFxAmount_ > 0.15f);
    if (transformerPressed_ || fadeGate)
    {
        if (transformerBpmMode_ || fadeGate)
        {
            const double gatesPerSec = (bpm_ / 60.0) * 4.0; // 1/16 note chopper
            chopperPhase_ += gatesPerSec / sampleRate_;
            if (chopperPhase_ >= 1.0)
                chopperPhase_ -= 1.0;
            targetGate = (chopperPhase_ < 0.5) ? 1.0f : 0.0f;
        }
        else
        {
            targetGate = 0.0f;
        }
    }
    const float gateCoeff = static_cast<float>(1.0 - std::exp(-1.0 / (0.0012 * sampleRate_)));
    gateGain_ += (targetGate - gateGain_) * gateCoeff;
    ioL *= gateGain_;
    ioR *= gateGain_;
}

void BattleFXRack::processDubEcho(float& ioL, float& ioR, bool fadeArmed) noexcept
{
    const float fadeEchoSend = (fadeArmed && fadeFxPreset_ == FadeFxPreset::EchoOut)
                                   ? fadeFxAmount_ * 0.75f
                                   : 0.0f;
    const float targetEchoSend = std::max(dubEchoActive_ ? 0.65f : 0.0f, fadeEchoSend);
    echoSendSmooth_ += (targetEchoSend - echoSendSmooth_) * 0.005f;

    const double beatSec = 60.0 / bpm_;
    const double delaySec = echoOutMode_ ? beatSec : (beatSec * 0.5);
    const size_t delaySamples = std::clamp(
        static_cast<size_t>(delaySec * sampleRate_),
        static_cast<size_t>(64),
        kMaxDelaySamples - 2);

    const size_t readPos = (delayWritePos_ + kMaxDelaySamples - delaySamples) % kMaxDelaySamples;
    const float wetL = delayL_[readPos];
    const float wetR = delayR_[readPos];

    // Warm tape-filtered feedback path
    echoLpL_ += 0.25f * (wetL - echoLpL_);
    echoLpR_ += 0.25f * (wetR - echoLpR_);

    const float feedback = (echoSendSmooth_ > 0.01f) ? 0.52f : 0.42f;
    delayL_[delayWritePos_] = ioL * echoSendSmooth_ + echoLpL_ * feedback;
    delayR_[delayWritePos_] = ioR * echoSendSmooth_ + echoLpR_ * feedback;
    delayWritePos_ = (delayWritePos_ + 1) % kMaxDelaySamples;

    const float dryScale = (dubEchoActive_ && echoOutMode_) ? 0.0f : 1.0f;
    ioL = ioL * dryScale + wetL * 0.65f;
    ioR = ioR * dryScale + wetR * 0.65f;
}

void BattleFXRack::processSample(float& ioL, float& ioR) noexcept
{
    const bool fadeArmed = fadeFxArmed_.load(std::memory_order_relaxed);
    const bool lowEq = lowEqMode_.load(std::memory_order_relaxed);

    processColorFilter(ioL, ioR, fadeArmed, lowEq);
    processLofiCrackle(ioL, ioR);
    processTransformerGate(ioL, ioR, fadeArmed);
    processDubEcho(ioL, ioR, fadeArmed);
}

} // namespace miniscratch
