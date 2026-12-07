// SPDX-License-Identifier: GPL-3.0-or-later
#include "ScratchResampler.h"

#include <algorithm>
#include <cmath>

namespace miniscratch
{

namespace
{
[[nodiscard]] inline int wrapOrClampIndex(int idx, int length, bool loopWrap) noexcept
{
    if (length <= 0)
        return 0;

    if (loopWrap)
    {
        int m = idx % length;
        if (m < 0)
            m += length;
        return m;
    }

    return std::clamp(idx, 0, length - 1);
}
} // namespace

void ScratchResampler::prepare(double outputSampleRate) noexcept
{
    outputSampleRate_ = std::max(8000.0, outputSampleRate);
    reset();
}

void ScratchResampler::reset() noexcept
{
    aaStateL_ = 0.0f;
    aaStateR_ = 0.0f;
}

float ScratchResampler::sampleCubicHermite(const float* data,
                                           int numSamples,
                                           double pos,
                                           bool loopWrap) noexcept
{
    if (data == nullptr || numSamples <= 0)
        return 0.0f;

    if (numSamples == 1)
        return data[0];

    const double fl = std::floor(pos);
    const int i0 = static_cast<int>(fl);
    const float t = static_cast<float>(pos - fl);

    const float ym1 = data[wrapOrClampIndex(i0 - 1, numSamples, loopWrap)];
    const float y0  = data[wrapOrClampIndex(i0,     numSamples, loopWrap)];
    const float y1  = data[wrapOrClampIndex(i0 + 1, numSamples, loopWrap)];
    const float y2  = data[wrapOrClampIndex(i0 + 2, numSamples, loopWrap)];

    // 4-point, 3rd-order Catmull-Rom / Hermite spline (zero latency, smooth derivatives)
    const float c0 = y0;
    const float c1 = 0.5f * (y1 - ym1);
    const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
    const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);

    return ((c3 * t + c2) * t + c1) * t + c0;
}

void ScratchResampler::processStereo(const float* left,
                                     const float* right,
                                     int numSamples,
                                     double pos,
                                     double absSpeed,
                                     bool loopWrap,
                                     float& outL,
                                     float& outR) noexcept
{
    if (left == nullptr || numSamples <= 0)
    {
        outL = 0.0f;
        outR = 0.0f;
        return;
    }

    float sL = sampleCubicHermite(left, numSamples, pos, loopWrap);
    float sR = (right != nullptr)
                   ? sampleCubicHermite(right, numSamples, pos, loopWrap)
                   : sL;

    // Continuous speed-adaptive anti-aliasing LPF (1.0 at <=1.0x -> smoothly tapers as speed rises,
    // with zero branch discontinuity when decelerating across 1.0x..2.0x!)
    const float cutoffRatio = static_cast<float>(std::clamp(1.0 / std::max(1.0, absSpeed), 0.08, 1.0));
    aaStateL_ += cutoffRatio * (sL - aaStateL_);
    aaStateR_ += cutoffRatio * (sR - aaStateR_);
    outL = aaStateL_;
    outR = aaStateR_;
}

} // namespace miniscratch
