// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>

namespace miniscratch
{

// Zero-latency 4-point Cubic Hermite (Catmull-Rom) variable-rate audio resampler
// with adaptive one-pole anti-aliasing smoothing for high-speed (>1.5x) scratches/spinbacks.
class ScratchResampler
{
public:
    void prepare(double outputSampleRate) noexcept;
    void reset() noexcept;

    // Sample a channel buffer at fractional position `pos` (in source samples),
    // handling forward, reverse, loop wrap, and safe boundary clamping without allocations.
    [[nodiscard]] static float sampleCubicHermite(const float* data,
                                                  int numSamples,
                                                  double pos,
                                                  bool loopWrap) noexcept;

    // Resample one stereo frame at `pos` with instantaneous playback speed `absSpeed`.
    void processStereo(const float* left,
                       const float* right,
                       int numSamples,
                       double pos,
                       double absSpeed,
                       bool loopWrap,
                       float& outL,
                       float& outR) noexcept;

private:
    double outputSampleRate_ { 48000.0 };
    float aaStateL_ { 0.0f };
    float aaStateR_ { 0.0f };
};

} // namespace miniscratch
