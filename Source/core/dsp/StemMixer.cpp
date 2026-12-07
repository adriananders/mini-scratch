// SPDX-License-Identifier: GPL-3.0-or-later
#include "StemMixer.h"

#include <algorithm>
#include <cmath>

namespace miniscratch
{

namespace
{
constexpr double kTwoPi = 6.28318530717958647692;
} // namespace

void StemMixer::prepare(double sampleRate) noexcept
{
    sampleRate_ = std::max(8000.0, sampleRate);
    lowCoeff_ = static_cast<float>(1.0 - std::exp(-kTwoPi * 240.0 / sampleRate_));
    highCoeff_ = static_cast<float>(1.0 - std::exp(-kTwoPi * 5200.0 / sampleRate_));
    gainSmoothCoeff_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.008 * sampleRate_)));
    reset();
}

void StemMixer::reset() noexcept
{
    lpMid_ = 0.0f;
    hpMid_ = 0.0f;
    lpSide_ = 0.0f;
    for (size_t i = 0; i < 4; ++i)
        smoothGains_[i] = getEffectiveStemGain(static_cast<StemIndex>(i));
}

void StemMixer::setStemGain(StemIndex stem, float gain01) noexcept
{
    const auto idx = static_cast<size_t>(stem);
    if (idx < 4)
        gains_[idx] = std::clamp(gain01, 0.0f, 1.5f);
}

void StemMixer::toggleStemMute(StemIndex stem) noexcept
{
    const auto idx = static_cast<size_t>(stem);
    if (idx < 4)
    {
        acapellaActive_ = false;
        instrumentalActive_ = false;
        muted_[idx] = ! muted_[idx];
    }
}

void StemMixer::soloStem(StemIndex stem) noexcept
{
    const auto target = static_cast<size_t>(stem);
    if (target >= 4)
        return;

    bool alreadySoloed = ! muted_[target];
    for (size_t i = 0; i < 4; ++i)
    {
        if (i != target && ! muted_[i])
            alreadySoloed = false;
    }

    acapellaActive_ = false;
    instrumentalActive_ = false;
    if (alreadySoloed)
    {
        clearAllMutes();
    }
    else
    {
        for (size_t i = 0; i < 4; ++i)
            muted_[i] = (i != target);
    }
}

void StemMixer::setStemMuted(StemIndex stem, bool muted) noexcept
{
    const auto idx = static_cast<size_t>(stem);
    if (idx < 4)
        muted_[idx] = muted;
}

void StemMixer::clearAllMutes() noexcept
{
    muted_.fill(false);
    acapellaActive_ = false;
    instrumentalActive_ = false;
}

void StemMixer::toggleAcapella() noexcept
{
    setAcapella(! acapellaActive_);
}

void StemMixer::toggleInstrumental() noexcept
{
    setInstrumental(! instrumentalActive_);
}

void StemMixer::setAcapella(bool active) noexcept
{
    acapellaActive_ = active;
    if (active)
    {
        instrumentalActive_ = false;
        muted_ = { false, true, true, true };
    }
    else if (! instrumentalActive_)
    {
        muted_.fill(false);
    }
}

void StemMixer::setInstrumental(bool active) noexcept
{
    instrumentalActive_ = active;
    if (active)
    {
        acapellaActive_ = false;
        muted_ = { true, false, false, false };
    }
    else if (! acapellaActive_)
    {
        muted_.fill(false);
    }
}

bool StemMixer::isStemMuted(StemIndex stem) const noexcept
{
    const auto idx = static_cast<size_t>(stem);
    return (idx < 4) ? muted_[idx] : false;
}

float StemMixer::getEffectiveStemGain(StemIndex stem) const noexcept
{
    const auto idx = static_cast<size_t>(stem);
    if (idx >= 4)
        return 0.0f;
    return muted_[idx] ? 0.0f : gains_[idx];
}

void StemMixer::processFourStems(const std::array<float, 4>& stemL,
                                 const std::array<float, 4>& stemR,
                                 float& outL,
                                 float& outR) noexcept
{
    float sumL = 0.0f;
    float sumR = 0.0f;
    for (size_t i = 0; i < 4; ++i)
    {
        const float target = muted_[i] ? 0.0f : gains_[i];
        smoothGains_[i] += (target - smoothGains_[i]) * gainSmoothCoeff_;
        sumL += stemL[i] * smoothGains_[i];
        sumR += stemR[i] * smoothGains_[i];
    }
    outL = sumL;
    outR = sumR;
}

void StemMixer::processStereoFallback(float inL, float inR, float& outL, float& outR) noexcept
{
    for (size_t i = 0; i < 4; ++i)
    {
        const float target = muted_[i] ? 0.0f : gains_[i];
        smoothGains_[i] += (target - smoothGains_[i]) * gainSmoothCoeff_;
    }

    const float gVoc = smoothGains_[0];
    const float gDrm = smoothGains_[1];
    const float gBas = smoothGains_[2];
    const float gMel = smoothGains_[3];

    // Fast path: all stems unmuted at unity gain -> transparent bit-accurate pass-through!
    if (std::abs(gVoc - 1.0f) < 1e-4f && std::abs(gDrm - 1.0f) < 1e-4f
        && std::abs(gBas - 1.0f) < 1e-4f && std::abs(gMel - 1.0f) < 1e-4f)
    {
        outL = inL;
        outR = inR;
        return;
    }

    // Mid-Side + 3-band crossover decomposition for zero-latency vocal / bass / melody shaping
    const float mid = 0.5f * (inL + inR);
    const float side = 0.5f * (inL - inR);

    lpMid_ += lowCoeff_ * (mid - lpMid_);
    hpMid_ += highCoeff_ * (mid - hpMid_);
    lpSide_ += lowCoeff_ * (side - lpSide_);

    const float bassBand = lpMid_;             // < 240 Hz mono bass foundation
    const float vocalBand = hpMid_ - lpMid_;   // 240 Hz - 5.2 kHz centered vocal band
    const float highMid = mid - hpMid_;        // > 5.2 kHz hats / air / transients
    const float sideMel = side - lpSide_;      // Stereo instrumentation & synths

    const float reconMid = bassBand * gBas + vocalBand * gVoc + highMid * (0.5f * (gDrm + gVoc));
    const float reconSide = lpSide_ * gBas + sideMel * (0.65f * gMel + 0.35f * gDrm);

    outL = reconMid + reconSide;
    outR = reconMid - reconSide;
}

} // namespace miniscratch
