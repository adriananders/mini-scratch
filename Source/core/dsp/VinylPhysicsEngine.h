// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace miniscratch
{

// Qt-free vinyl slipmat & platter velocity observer inspired by Mixxx's AlphaBetaFilter
// (originally xwax pitch observer) enhanced with SC500 sticker-drift clamping,
// spinback inertia, and configurable vinyl motor start/brake torque.
class VinylPhysicsEngine
{
public:
    struct Config
    {
        double intervalsPerRev { 256.0 }; // Verified live on Numark MixTrack Go optical jog encoder
        double baseRpm { 33.333333333333336 };
        double alpha { 0.18 };            // Position tracking responsiveness (higher = tighter direct-drive)
        double beta { 0.18 / 32.0 };      // Velocity smoothing
        double slipmatTightness { 0.85 }; // 0.0 = loose butter-rug, 1.0 = tight direct-drive
        double startTimeSec { 0.09 };     // Motor start-up ramp time
        double brakeTimeSec { 0.28 };     // Motor stop / vinyl brake ramp time
        double driftClampMs { 14.0 };     // SC500 zero-velocity sticker-drift clamp window
        bool jogReverse { false };        // SC500 platter reverse toggle
    };

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    void setConfig(const Config& cfg) noexcept;
    [[nodiscard]] const Config& getConfig() const noexcept { return config_; }

    // Motor / transport controls
    void setMotorRunning(bool running, bool instant = false) noexcept;
    [[nodiscard]] bool isMotorRunning() const noexcept { return motorRunning_; }

    void setTargetPitchRate(double rateMultiplier) noexcept; // e.g., 0.0 to 64.0 (±100% or ±6 octaves!)
    [[nodiscard]] double getTargetPitchRate() const noexcept { return targetPitchRate_; }
    void setSlipReverse(bool reversed) noexcept { slipReverse_ = reversed; }
    void triggerBrake(bool active) noexcept { brakeFxActive_ = active; }

    // Capacitive platter interaction
    void setTouched(bool touched) noexcept;
    [[nodiscard]] bool isTouched() const noexcept { return touched_; }

    // Feed relative hardware ticks (+CW, -CCW)
    void addRelativeTicks(double ticks) noexcept;

    // Feed absolute anchored phase (0.0 .. 1.0 revolution) from Canonical MIDI Pitch Bend
    void setAnchoredPhase(double phase01, bool snapImmediately = false) noexcept;

    // Outer-rim temporary nudge (pitch bend)
    void addRimNudge(double ticks) noexcept;

    // Advance physics by 1 audio sample and return instantaneous playback rate
    // (+1.0 = normal forward speed, -1.0 = normal reverse, 0.0 = stopped).
    [[nodiscard]] double processSample() noexcept;

    [[nodiscard]] double getCurrentVelocity() const noexcept { return smoothedVelocity_; }
    [[nodiscard]] double getPlatterAngleRad() const noexcept { return platterAngleRad_; }

private:
    void stepObserver() noexcept;

    Config config_ {};
    double sampleRate_ { 48000.0 };
    double observerIntervalSamples_ { 48.0 }; // 1 kHz fixed internal observer rate (sample-clocked!)
    double observerSampleCounter_ { 0.0 };
    double velSmoothCoeff_ { 0.015 };

    // Alpha-Beta filter state
    double abPos_ { 0.0 };
    double abVel_ { 0.0 };
    double pendingTicks_ { 0.0 };
    double msSinceLastTick_ { 0.0 };

    // Anchored absolute phase state (Canonical MIDI deterministic mode)
    bool hasAnchoredPhase_ { false };
    double lastAnchoredPhase01_ { 0.0 };

    // Motor & torque state
    bool motorRunning_ { false };
    bool motorSpunUp_ { false };
    bool wasBraking_ { false };
    bool touched_ { false };
    bool slipReverse_ { false };
    bool brakeFxActive_ { false };
    double targetPitchRate_ { 1.0 };
    double brakeStartVel_ { 1.0 };
    double rimNudgeVelocity_ { 0.0 };
    double currentVelocity_ { 0.0 };
    double smoothedVelocity_ { 0.0 };
    double platterAngleRad_ { 0.0 };
};

} // namespace miniscratch
