// SPDX-License-Identifier: GPL-3.0-or-later
#include "TrainingEngine.h"

#include <algorithm>
#include <cmath>

namespace miniscratch
{

namespace
{
constexpr double kTwoPi = 6.28318530717958647692;
} // namespace

void TrainingEngine::prepare(double sampleRate) noexcept
{
    sampleRate_ = std::max(8000.0, sampleRate);
    telemetryDivider_ = std::max(1, static_cast<int>(sampleRate_ / 120.0));
    reset();
}

void TrainingEngine::reset() noexcept
{
    beatSampleCounter_ = 0.0;
    beatInBar_ = 0;
    clickSamplesRemaining_ = 0;
    clickPhase_ = 0.0;
    telemetryCounter_ = 0;
    barPhase01_.store(0.0f, std::memory_order_relaxed);
}

void TrainingEngine::setBpm(double bpm) noexcept
{
    bpm_ = std::clamp(bpm, 40.0, 220.0);
}

float TrainingEngine::processSampleAndTelemetry(float deck1Vel, float deck1FaderGain) noexcept
{
    const double samplesPerBeat = (60.0 / bpm_) * sampleRate_;
    beatSampleCounter_ += 1.0;

    if (beatSampleCounter_ >= samplesPerBeat)
    {
        beatSampleCounter_ -= samplesPerBeat;
        beatInBar_ = (beatInBar_ + 1) % 4;
        if (metronomeEnabled_.load(std::memory_order_relaxed))
        {
            isDownbeatClick_ = (beatInBar_ == 0);
            clickSamplesRemaining_ = static_cast<int>(sampleRate_ * 0.022); // Crisp 22 ms click
            clickPhase_ = 0.0;
        }
    }

    const float phase = static_cast<float>((static_cast<double>(beatInBar_) + beatSampleCounter_ / samplesPerBeat) * 0.25);
    barPhase01_.store(std::clamp(phase, 0.0f, 1.0f), std::memory_order_relaxed);

    // Record ~120 Hz telemetry snapshot for UI oscilloscope/trainer
    if (++telemetryCounter_ >= telemetryDivider_)
    {
        telemetryCounter_ = 0;
        const size_t w = ringWrite_.load(std::memory_order_relaxed);
        ring_[w] = { deck1Vel, deck1FaderGain, phase };
        ringWrite_.store((w + 1) % kTelemetrySize, std::memory_order_release);
    }

    if (clickSamplesRemaining_ <= 0)
        return 0.0f;

    const double clickFreq = isDownbeatClick_ ? 1480.0 : 980.0;
    const double env = static_cast<double>(clickSamplesRemaining_) / (sampleRate_ * 0.022);
    const float sample = static_cast<float>(std::sin(clickPhase_) * env * env * 0.35);
    clickPhase_ += (kTwoPi * clickFreq) / sampleRate_;
    --clickSamplesRemaining_;
    return sample;
}

void TrainingEngine::copyTelemetryHistory(std::array<TelemetrySample, kTelemetrySize>& dest) const noexcept
{
    const size_t head = ringWrite_.load(std::memory_order_acquire);
    for (size_t i = 0; i < kTelemetrySize; ++i)
        dest[i] = ring_[(head + i) % kTelemetrySize];
}

} // namespace miniscratch
