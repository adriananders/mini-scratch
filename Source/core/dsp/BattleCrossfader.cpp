// SPDX-License-Identifier: GPL-3.0-or-later
#include "BattleCrossfader.h"

#include <algorithm>
#include <cmath>

namespace miniscratch
{

namespace
{
constexpr float kPi = 3.14159265358979323846f;

[[nodiscard]] inline float raisedCosine(float v) noexcept
{
    const float clamped = std::clamp(v, 0.0f, 1.0f);
    return 0.5f - 0.5f * std::cos(kPi * clamped);
}
} // namespace

void BattleCrossfader::prepare(double sampleRate) noexcept
{
    sampleRate_ = std::max(8000.0, sampleRate);
    setConfig(config_);
    reset();
}

void BattleCrossfader::reset() noexcept
{
    float g1 = 1.0f;
    float g2 = 1.0f;
    computeTargetGains(getCalibratedPosition(), g1, g2);
    smoothGain1_ = g1;
    smoothGain2_ = g2;
    deck1WasClosed_ = (g1 < 0.05f);
}

void BattleCrossfader::setConfig(const Config& cfg) noexcept
{
    config_ = cfg;
    config_.calMin = std::clamp(config_.calMin, 0.0f, 0.35f);
    config_.calMax = std::clamp(config_.calMax, 0.65f, 1.0f);
    if (config_.calMax <= config_.calMin + 0.1f)
    {
        config_.calMin = 0.01f;
        config_.calMax = 0.99f;
    }
    config_.cutInLag = std::clamp(config_.cutInLag, 0.004f, 0.5f);
    config_.declickMs = std::clamp(config_.declickMs, 0.2f, 10.0f);

    const double tauSamples = std::max(1.0, (config_.declickMs * 0.001) * sampleRate_ * 0.33);
    smoothingCoeff_ = static_cast<float>(1.0 - std::exp(-1.0 / tauSamples));
}

void BattleCrossfader::setRawPosition(float rawPos01) noexcept
{
    rawPos_ = std::clamp(rawPos01, 0.0f, 1.0f);
}

float BattleCrossfader::getCalibratedPosition() const noexcept
{
    const float span = std::max(0.05f, config_.calMax - config_.calMin);
    return std::clamp((rawPos_ - config_.calMin) / span, 0.0f, 1.0f);
}

void BattleCrossfader::calibrateLeftEndpoint() noexcept
{
    // Leave a tiny 0.5% margin inside physical rail to guarantee zero bleed
    config_.calMin = std::clamp(rawPos_ + 0.005f, 0.0f, 0.35f);
}

void BattleCrossfader::calibrateRightEndpoint() noexcept
{
    config_.calMax = std::clamp(rawPos_ - 0.005f, 0.65f, 1.0f);
}

void BattleCrossfader::computeTargetGains(float calibratedPos01,
                                          float& outGain1,
                                          float& outGain2) const noexcept
{
    const float x = config_.hamster
                        ? (1.0f - std::clamp(calibratedPos01, 0.0f, 1.0f))
                        : std::clamp(calibratedPos01, 0.0f, 1.0f);
    const float cut = std::clamp(config_.cutInLag, 0.004f, 0.5f);

    // Continuous curve morph from razor battle cut (cut <= 0.15) to full-travel linear crossfade (cut == 0.50)
    const float linearMix = std::clamp((cut - 0.15f) / 0.35f, 0.0f, 1.0f);
    const float fadeSpan = cut + 0.5f * linearMix * linearMix; // 0.004..0.15 exact; 0.50 -> 1.00 full throw
    auto shapeGain = [linearMix](float raw01) noexcept {
        const float clamped = std::clamp(raw01, 0.0f, 1.0f);
        const float rc = raisedCosine(clamped);
        return rc + (clamped - rc) * linearMix;
    };

    if (config_.mixMode)
    {
        // Pure 2-deck DJ Mix Mode: smooth crossfade between Deck 1 (Left) and Deck 2 (Right)
        // Uses constant-power equal-loudness mixing (g1^2 + g2^2 = 1.0, zero center dip),
        // smoothly morphing to pure linear crossfade (1 - x, x) as cutInLag approaches 0.50!
        const float angle = x * (0.5f * kPi);
        const float cp1 = std::cos(angle);
        const float cp2 = std::sin(angle);
        const float lin1 = 1.0f - x;
        const float lin2 = x;
        outGain1 = cp1 + (lin1 - cp1) * linearMix;
        outGain2 = cp2 + (lin2 - cp2) * linearMix;
        return;
    }

    float faderG1 = 1.0f;
    float faderG2 = 1.0f;

    if (config_.curveMode == CurveMode::BattleCut)
    {
        // Deck 1 open on Left (x=0), fades out toward Right (x=1)
        const float g1Raw = (x >= (1.0f - fadeSpan)) ? std::clamp((1.0f - x) / fadeSpan, 0.0f, 1.0f) : 1.0f;
        // Deck 2 fades in from Left (x=0), open on Right (x=1)
        const float g2Raw = (x <= fadeSpan) ? std::clamp(x / fadeSpan, 0.0f, 1.0f) : 1.0f;
        faderG1 = shapeGain(g1Raw);
        faderG2 = shapeGain(g2Raw);
    }
    else if (config_.curveMode == CurveMode::ConstantPower)
    {
        // Constant-power equal-loudness curve (Mixxx EngineXfader style)
        const float angle = x * (0.5f * kPi);
        faderG1 = std::cos(angle);
        faderG2 = std::sin(angle);
    }
    else
    {
        // Linear blend
        faderG1 = 1.0f - x;
        faderG2 = x;
    }

    // Per-deck crossfader assignment: routed to crossfader (XFADE) vs. passthrough (THRU = always audible)
    outGain1 = config_.deck1UseCrossfader ? faderG1 : 1.0f;
    outGain2 = config_.cutBeat ? faderG2 : 1.0f;
}

BattleCrossfader::SampleResult BattleCrossfader::processSample() noexcept
{
    float targetG1 = 1.0f;
    float targetG2 = 1.0f;
    computeTargetGains(getCalibratedPosition(), targetG1, targetG2);

    // Shinobi Fader Start edge detection (closed -> open transition on Deck 1)
    bool triggered = false;
    const bool isNowOpen = (targetG1 > 0.25f);
    if (config_.faderStart && deck1WasClosed_ && isNowOpen)
        triggered = true;
    deck1WasClosed_ = (targetG1 < 0.05f);

    // Per-sample de-click exponential smoothing
    smoothGain1_ += (targetG1 - smoothGain1_) * smoothingCoeff_;
    smoothGain2_ += (targetG2 - smoothGain2_) * smoothingCoeff_;

    if (std::abs(targetG1 - smoothGain1_) < 1e-5f)
        smoothGain1_ = targetG1;
    if (std::abs(targetG2 - smoothGain2_) < 1e-5f)
        smoothGain2_ = targetG2;

    return { smoothGain1_, smoothGain2_, triggered };
}

} // namespace miniscratch
