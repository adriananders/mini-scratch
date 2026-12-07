// SPDX-License-Identifier: GPL-3.0-or-later
#include "VinylPhysicsEngine.h"

#include <algorithm>
#include <cmath>

namespace miniscratch
{

namespace
{
constexpr double kTwoPi = 6.28318530717958647692;
constexpr double kObserverDt = 0.001; // 1 ms sample-clocked observer step (deterministic!)
constexpr double kMaxScratchSpeed = 16.0;
} // namespace

void VinylPhysicsEngine::prepare(double sampleRate) noexcept
{
    sampleRate_ = std::max(8000.0, sampleRate);
    observerIntervalSamples_ = std::max(1.0, sampleRate_ * kObserverDt);
    velSmoothCoeff_ = 1.0 - std::exp(-1.0 / (0.0018 * sampleRate_));
    reset();
}

void VinylPhysicsEngine::reset() noexcept
{
    observerSampleCounter_ = 0.0;
    abPos_ = 0.0;
    abVel_ = 0.0;
    pendingTicks_ = 0.0;
    msSinceLastTick_ = 1000.0;
    hasAnchoredPhase_ = false;
    lastAnchoredPhase01_ = 0.0;
    rimNudgeVelocity_ = 0.0;
    motorSpunUp_ = motorRunning_;
    wasBraking_ = false;
    brakeStartVel_ = 1.0;
    currentVelocity_ = motorRunning_ ? targetPitchRate_ : 0.0;
    smoothedVelocity_ = currentVelocity_;
    platterAngleRad_ = 0.0;
}

void VinylPhysicsEngine::setConfig(const Config& cfg) noexcept
{
    config_ = cfg;
    config_.intervalsPerRev = std::max(16.0, config_.intervalsPerRev);
    config_.baseRpm = std::clamp(config_.baseRpm, 16.0, 78.0);
    config_.slipmatTightness = std::clamp(config_.slipmatTightness, 0.0, 1.0);
    // Map user-friendly slipmatTightness [0..1] onto responsive alpha/beta coefficients
    config_.alpha = 0.08 + 0.24 * config_.slipmatTightness;
    config_.beta = config_.alpha / 28.0;
    config_.startTimeSec = std::clamp(config_.startTimeSec, 0.005, 3.0);
    config_.brakeTimeSec = std::clamp(config_.brakeTimeSec, 0.005, 5.0);
    config_.driftClampMs = std::clamp(config_.driftClampMs, 2.0, 60.0);
}

void VinylPhysicsEngine::setMotorRunning(bool running, bool instant) noexcept
{
    motorRunning_ = running;
    if (! running)
        motorSpunUp_ = false;
    if (instant)
    {
        currentVelocity_ = running ? (slipReverse_ ? -targetPitchRate_ : targetPitchRate_) : 0.0;
        smoothedVelocity_ = currentVelocity_;
        abVel_ = currentVelocity_;
        motorSpunUp_ = running;
    }
}

void VinylPhysicsEngine::setTargetPitchRate(double rateMultiplier) noexcept
{
    targetPitchRate_ = std::clamp(rateMultiplier, 0.0, 64.5);
}

void VinylPhysicsEngine::setTouched(bool touched) noexcept
{
    if (touched_ == touched)
        return;

    touched_ = touched;
    motorSpunUp_ = false;
    wasBraking_ = false;
    if (touched_)
    {
        // Hand lands on record: start smoothly from current velocity so audio never clicks
        abPos_ = 0.0;
        abVel_ = smoothedVelocity_;
        pendingTicks_ = 0.0;
        msSinceLastTick_ = 0.0;
        rimNudgeVelocity_ = 0.0;
    }
    else
    {
        // Hand lifted: preserve spinback momentum in currentVelocity_ so torque ramps naturally
        currentVelocity_ = smoothedVelocity_;
        pendingTicks_ = 0.0;
    }
}

void VinylPhysicsEngine::addRelativeTicks(double ticks) noexcept
{
    const double signedTicks = config_.jogReverse ? -ticks : ticks;
    pendingTicks_ += signedTicks;
    if (std::abs(signedTicks) > 1e-9)
        msSinceLastTick_ = 0.0;
}

void VinylPhysicsEngine::setAnchoredPhase(double phase01, bool snapImmediately) noexcept
{
    phase01 = phase01 - std::floor(phase01); // Wrap cleanly into [0, 1)
    if (! hasAnchoredPhase_ || snapImmediately)
    {
        lastAnchoredPhase01_ = phase01;
        hasAnchoredPhase_ = true;
        return;
    }

    // Shortest wrapped angular delta in revolutions (-0.5 .. +0.5)
    double deltaRev = phase01 - lastAnchoredPhase01_;
    if (deltaRev > 0.5)
        deltaRev -= 1.0;
    else if (deltaRev < -0.5)
        deltaRev += 1.0;

    lastAnchoredPhase01_ = phase01;
    const double ticks = deltaRev * config_.intervalsPerRev;
    if (touched_)
        addRelativeTicks(ticks);
    else
        addRimNudge(ticks);
}

void VinylPhysicsEngine::addRimNudge(double ticks) noexcept
{
    if (touched_)
        return;
    const double dir = config_.jogReverse ? -1.0 : 1.0;
    if (motorRunning_)
    {
        // Classic outer-rim pitch bend while playing
        rimNudgeVelocity_ = std::clamp(rimNudgeVelocity_ + dir * ticks * 0.02, -0.45, 0.45);
    }
    else
    {
        // When paused, allow smooth outer-rim cue-jog scrubbing (so the platter responds even without top touch!)
        const double intervalsPerSec = (config_.baseRpm * config_.intervalsPerRev) / 60.0;
        const double velImpulse = (intervalsPerSec > 0.0) ? ((dir * ticks) / (intervalsPerSec * 0.025)) : 0.0;
        currentVelocity_ = std::clamp(currentVelocity_ + velImpulse * 0.45, -4.0, 4.0);
    }
}

void VinylPhysicsEngine::stepObserver() noexcept
{
    const double intervalsPerSec = (config_.baseRpm * config_.intervalsPerRev) / 60.0;
    const double dx = (intervalsPerSec > 0.0) ? (pendingTicks_ / intervalsPerSec) : 0.0;
    pendingTicks_ = 0.0;

    if (std::abs(dx) < 1e-12)
        msSinceLastTick_ += 1.0;
    else
        msSinceLastTick_ = 0.0;

    if (touched_)
    {
        // Alpha-Beta position/velocity observer (Mixxx / xwax model)
        const double predictedX = abPos_ + abVel_ * kObserverDt;
        const double residualX = dx - predictedX;

        abPos_ = predictedX + residualX * config_.alpha - dx;
        abVel_ = abVel_ + (residualX * config_.beta) / kObserverDt;

        // SC500 Sticker-Drift Correction: when finger holds platter motionless,
        // smoothly damp velocity to exact 0.0 without hard stepping.
        if (msSinceLastTick_ >= config_.driftClampMs)
        {
            abVel_ *= 0.72;
            if (std::abs(abVel_) < 0.002)
            {
                abVel_ = 0.0;
                abPos_ = 0.0;
            }
        }

        currentVelocity_ = std::clamp(abVel_, -kMaxScratchSpeed, kMaxScratchSpeed);
    }
    else
    {
        // Platter released: apply turntable motor torque or vinyl brake curve
        double targetVel = 0.0;
        if (motorRunning_ && ! brakeFxActive_)
        {
            targetVel = (slipReverse_ ? -targetPitchRate_ : targetPitchRate_) + rimNudgeVelocity_;
        }

        const bool braking = (! motorRunning_ || brakeFxActive_);
        if (braking)
        {
            motorSpunUp_ = false;
            if (! wasBraking_)
            {
                wasBraking_ = true;
                brakeStartVel_ = std::max(0.25, std::abs(currentVelocity_));
            }
            // Authentic turntable / tape-stop friction deceleration:
            // sweeps smoothly from current velocity down to 0.0 in `brakeTimeSec` seconds!
            const double decelPerStep = brakeStartVel_ * (kObserverDt / std::max(0.015, config_.brakeTimeSec));
            if (std::abs(currentVelocity_) <= decelPerStep)
                currentVelocity_ = 0.0;
            else
                currentVelocity_ -= (currentVelocity_ > 0.0 ? decelPerStep : -decelPerStep);
        }
        else
        {
            wasBraking_ = false;
            // Keep authentic vinyl motor torque on start/spinback recovery,
            // while giving snappy ~5 ms musical tracking once running for octave & fretted pitch melodies!
            const double rampSec = motorSpunUp_ ? 0.014 : config_.startTimeSec;
            const double coeff = 1.0 - std::exp(-kObserverDt / std::max(0.004, rampSec * 0.35));

            currentVelocity_ += (targetVel - currentVelocity_) * coeff;
            if (! motorSpunUp_ && std::abs(targetVel) > 1e-4
                && std::abs(currentVelocity_ - targetVel) <= std::max(0.05, std::abs(targetVel) * 0.08))
            {
                motorSpunUp_ = true;
            }
            if (std::abs(targetVel) < 1e-6 && std::abs(currentVelocity_) < 0.001)
                currentVelocity_ = 0.0;
        }

        // Decay rim nudge smoothly back to zero
        rimNudgeVelocity_ *= 0.92;
        if (std::abs(rimNudgeVelocity_) < 1e-4)
            rimNudgeVelocity_ = 0.0;

        abVel_ = currentVelocity_;
    }
}

double VinylPhysicsEngine::processSample() noexcept
{
    observerSampleCounter_ += 1.0;
    if (observerSampleCounter_ >= observerIntervalSamples_)
    {
        observerSampleCounter_ -= observerIntervalSamples_;
        stepObserver();
    }

    // Per-sample velocity smoothing eliminates 1 ms observer stair-stepping during scratches
    smoothedVelocity_ += (currentVelocity_ - smoothedVelocity_) * velSmoothCoeff_;
    if (std::abs(currentVelocity_) < 1e-6 && std::abs(smoothedVelocity_) < 1e-4)
        smoothedVelocity_ = 0.0;

    // Track visual platter angle (33.33 RPM => baseRpm / 60 rev/s)
    const double revPerSample = (config_.baseRpm / 60.0) / sampleRate_;
    platterAngleRad_ += smoothedVelocity_ * revPerSample * kTwoPi;
    if (platterAngleRad_ >= kTwoPi)
        platterAngleRad_ -= kTwoPi;
    else if (platterAngleRad_ < 0.0)
        platterAngleRad_ += kTwoPi;

    return smoothedVelocity_;
}

} // namespace miniscratch
