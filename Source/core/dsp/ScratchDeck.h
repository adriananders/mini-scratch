// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../controller/ControlEvent.h"
#include "../io/CrateStore.h"
#include "../io/SampleCache.h"
#include "BattleFXRack.h"
#include "PitchQuantizer.h"
#include "PitchSynthEngine.h"
#include "ScratchResampler.h"
#include "StemMixer.h"
#include "VinylPhysicsEngine.h"

#include <array>
#include <atomic>
#include <memory>

namespace miniscratch
{

// Single real-time scratch / beat deck combining:
// - Lock-free LoadedSample pointer swap (never frees memory on audio thread!)
// - 4 Hot Cues + temporary Cue + Groove Anchor deterministic seeking
// - Loops GO auto-looping (Small / Normal / Large banks)
// - Ultra-Pitch (±8%, ±16%, ±50%, ±100%)
// - VinylPhysicsEngine + 4-pt Cubic Hermite ScratchResampler + StemMixer + PitchSynth + BattleFXRack
class ScratchDeck
{
public:
    struct UiSnapshot
    {
        double playheadNorm { 0.0 };
        double platterAngleRad { 0.0 };
        double currentVelocity { 0.0 };
        double pitchRangePercent { 100.0 };
        double pitchNormalized { 0.0 };
        double signedPitchNormalized { 0.0 };
        double effectivePitchSemitones { 0.0 };
        PitchMode pitchMode { PitchMode::Percent };
        int pitchOctaveRange { 2 };
        bool pitchSnapEnabled { false };
        PitchScale pitchScale { PitchScale::Chromatic };
        bool pitchPolarityInverted { false };
        double bpm { 92.0 };
        float peakLevel { 0.0f };
        float channelLevel { 0.9f };
        float filterKnob { 0.0f };
        bool lowEqMode { false };
        bool playing { false };
        bool touched { false };
        bool loopWholeTrack { true };
        bool loopActive { false };
        double loopStartNorm { 0.0 };
        double loopEndNorm { 0.0 };
        int activeLoopPad { -1 };
        int sliceLoopPad { -1 }; // 0..3 when single-pad slice loop is locked, -1 otherwise
        bool acapella { false };
        bool instrumental { false };
        bool pflActive { false };
        PadBank activePadBank { PadBank::HotCues };
        std::array<double, 4> hotCues { -1.0, -1.0, -1.0, -1.0 };
        std::array<bool, 4> stemMuted { false, false, false, false };
        int activeSynthSemitone { 0 };
        bool synthActive { false };
    };

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    // Called from UI / background loader thread (NEVER frees old sample on audio thread!)
    void setSample(const std::shared_ptr<const LoadedSample>& sample);
    void applyPreset(const DeckPreset& preset, const std::shared_ptr<const LoadedSample>& sample);
    [[nodiscard]] std::shared_ptr<const LoadedSample> getCurrentSampleShared() const;

    // Transport & Cueing (called on audio thread)
    void setPlaying(bool playing, bool instant = false) noexcept;
    void togglePlayPause() noexcept;
    void stutterPlay() noexcept;
    void handleCueButton(bool pressed) noexcept;
    void triggerHotCue(int cueIndex, bool setIfEmpty = true, bool exitSliceLoop = true) noexcept;
    void triggerHotCueSliceLoop(int cueIndex) noexcept;
    void clearHotCue(int cueIndex) noexcept;
    void jumpToNormalizedPosition(double norm01, bool resetObserver = true) noexcept;
    void triggerFaderStart() noexcept;

    // Platter & Pitch
    void setJogTouch(bool touched) noexcept;
    void addJogTicks(double ticks) noexcept;
    void setAnchoredPhase01(double phase01) noexcept;
    void addRimNudge(double ticks) noexcept;
    void setPitchNormalized(float normMinus1To1) noexcept;
    void cyclePitchRange() noexcept;
    void setPitchRangePercent(double pct) noexcept;
    void setPitchMode(PitchMode mode) noexcept;
    void setPitchOctaveRange(int octaves1To6) noexcept;
    void setPitchSnapEnabled(bool enabled) noexcept;
    void setPitchScale(PitchScale scale) noexcept;
    void setPitchPolarityInverted(bool inverted) noexcept;
    void syncToBpm(double masterBpm) noexcept;

    // Loops GO
    void toggleAutoLoop(int padIndex) noexcept;
    void cycleLoopBank() noexcept;
    void disableLoop() noexcept
    {
        loopActive_ = false;
        activeLoopPad_ = -1;
        activeSliceLoopPad_ = -1;
        uiLoopActive_.store(false, std::memory_order_relaxed);
        uiActiveLoopPad_.store(-1, std::memory_order_relaxed);
        uiSliceLoopPad_.store(-1, std::memory_order_relaxed);
    }

    // Pads, Stems, FX & Mixer
    void setPadBank(PadBank bank) noexcept { activePadBank_ = bank; }
    void cyclePadBank() noexcept;
    [[nodiscard]] PadBank getPadBank() const noexcept { return activePadBank_; }
    void handlePadFx(int padIndex, bool pressed, bool shifted) noexcept;
    void setChannelLevel(float level01) noexcept;
    [[nodiscard]] float getChannelLevel() const noexcept { return uiChannelLevel_.load(std::memory_order_relaxed); }
    [[nodiscard]] double getPitchNormalized() const noexcept { return uiPitchNormalized_.load(std::memory_order_relaxed); }
    void setPflEnabled(bool enabled) noexcept { pflEnabled_ = enabled; }
    void togglePfl() noexcept { pflEnabled_ = ! pflEnabled_; }
    [[nodiscard]] bool isPflEnabled() const noexcept { return pflEnabled_; }
    void setLoopWholeTrack(bool loop) noexcept { loopWholeTrack_ = loop; }
    [[nodiscard]] bool isLoopWholeTrack() const noexcept { return loopWholeTrack_; }

    // Direct access to sub-processors for configuration
    VinylPhysicsEngine& vinyl() noexcept { return vinyl_; }
    const VinylPhysicsEngine& vinyl() const noexcept { return vinyl_; }
    StemMixer& stems() noexcept { return stems_; }
    const StemMixer& stems() const noexcept { return stems_; }
    PitchSynthEngine& pitchSynth() noexcept { return pitchSynth_; }
    const PitchSynthEngine& pitchSynth() const noexcept { return pitchSynth_; }
    BattleFXRack& fx() noexcept { return fx_; }
    const BattleFXRack& fx() const noexcept { return fx_; }

    // Real-time audio render (1 stereo sample, zero allocations, zero locks!)
    void processSample(float& outL, float& outR) noexcept;

    // Lock-free UI snapshot
    [[nodiscard]] UiSnapshot getUiSnapshot() const noexcept;

private:
    void updateEffectiveRate() noexcept;
    void armJumpDeclick() noexcept;

    double sampleRate_ { 48000.0 };

    // Lock-free sample ownership ring (loader thread owns shared_ptrs; audio thread reads raw ptr)
    static constexpr size_t kSampleRingSize = 4;
    std::array<std::shared_ptr<const LoadedSample>, kSampleRingSize> sampleOwnerRing_ {};
    size_t sampleRingWrite_ { 0 };
    std::atomic<const LoadedSample*> activeSample_ { nullptr };

    VinylPhysicsEngine vinyl_ {};
    ScratchResampler resampler_ {};
    StemMixer stems_ {};
    PitchSynthEngine pitchSynth_ {};
    BattleFXRack fx_ {};

    double playheadSamples_ { 0.0 };
    double tempCueNorm_ { 0.0 };
    std::array<double, 4> hotCuesNorm_ { 0.0, 0.25, 0.5, 0.75 };
    int lastActiveCue_ { 0 };

    // Pitch & BPM
    double pitchNormalized_ { 0.0 };    // Physical fader position: -1.0 (top) .. +1.0 (bottom)
    double pitchRangePercent_ { 100.0 }; // ±6 .. ±100%
    PitchMode pitchMode_ { PitchMode::Percent };
    int pitchOctaveRange_ { 2 };         // ±1 .. ±6 octaves
    bool pitchSnapEnabled_ { false };    // Fretted vs Unfretted (only active in Octave mode!)
    PitchScale pitchScale_ { PitchScale::Chromatic };
    bool pitchPolarityInverted_ { false };
    int lastSnappedSemitone_ { 0 };
    bool hasSnappedSemitone_ { false };
    double effectivePitchSemitones_ { 0.0 };
    double syncRatio_ { 1.0 };

    // Auto-loop & single-pad slice loop state
    bool loopWholeTrack_ { true };
    bool loopActive_ { false };
    int activeLoopPad_ { -1 };
    int activeSliceLoopPad_ { -1 };
    int loopBank_ { 1 }; // 0=Small, 1=Normal, 2=Large
    double loopStartSamples_ { 0.0 };
    double loopEndSamples_ { 0.0 };

    // Mixer & state
    float channelLevel_ { 0.9f };
    float smoothLevel_ { 0.9f };
    float peakMeter_ { 0.0f };
    bool pflEnabled_ { false };
    bool cuePreviewing_ { false };
    bool slipReverseHeld_ { false };
    PadBank activePadBank_ { PadBank::HotCues };

    // Click-free stop envelope, phono DC blocker, and cue-jump micro-crossfade
    float motionGain_ { 0.0f };
    float motionAttackCoeff_ { 0.02f };
    float motionReleaseCoeff_ { 0.004f };
    float dcBlockerR_ { 0.9979f };
    float dcPrevInL_ { 0.0f };
    float dcPrevInR_ { 0.0f };
    float dcPrevOutL_ { 0.0f };
    float dcPrevOutR_ { 0.0f };
    float lastDryL_ { 0.0f };
    float lastDryR_ { 0.0f };
    float jumpHoldL_ { 0.0f };
    float jumpHoldR_ { 0.0f };
    int jumpFadeTotal_ { 144 };
    int jumpFadeRemaining_ { 0 };

    // Atomic UI telemetry mirrors (written on audio thread / read safely from UI thread)
    std::atomic<double> uiPlayheadNorm_ { 0.0 };
    std::atomic<double> uiAngleRad_ { 0.0 };
    std::atomic<double> uiVelocity_ { 0.0 };
    std::atomic<double> uiPitchNormalized_ { 0.0 };
    std::atomic<double> uiPitchRangePercent_ { 100.0 };
    std::atomic<double> uiEffectiveSemitones_ { 0.0 };
    std::atomic<uint8_t> uiPitchMode_ { static_cast<uint8_t>(PitchMode::Percent) };
    std::atomic<int> uiPitchOctaveRange_ { 2 };
    std::atomic<bool> uiPitchSnapEnabled_ { false };
    std::atomic<uint8_t> uiPitchScale_ { static_cast<uint8_t>(PitchScale::Chromatic) };
    std::atomic<bool> uiPitchPolarityInverted_ { false };
    std::atomic<float> uiChannelLevel_ { 0.9f };
    std::atomic<float> uiPeak_ { 0.0f };
    std::atomic<bool> uiPlaying_ { false };
    std::atomic<bool> uiTouched_ { false };
    std::atomic<bool> uiLoopActive_ { false };
    std::atomic<double> uiLoopStartNorm_ { 0.0 };
    std::atomic<double> uiLoopEndNorm_ { 0.0 };
    std::atomic<int> uiActiveLoopPad_ { -1 };
    std::atomic<int> uiSliceLoopPad_ { -1 };
};

} // namespace miniscratch
