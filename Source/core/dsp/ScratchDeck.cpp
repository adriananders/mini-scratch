// SPDX-License-Identifier: GPL-3.0-or-later
#include "ScratchDeck.h"

#include <algorithm>
#include <cmath>

namespace miniscratch
{

void ScratchDeck::prepare(double sampleRate) noexcept
{
    sampleRate_ = std::max(8000.0, sampleRate);
    motionAttackCoeff_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.0012 * sampleRate_)));
    motionReleaseCoeff_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.0055 * sampleRate_)));
    dcBlockerR_ = static_cast<float>(std::exp(-2.0 * 3.14159265358979323846 * 16.0 / sampleRate_));
    jumpFadeTotal_ = std::max(16, static_cast<int>(0.003 * sampleRate_)); // 3 ms de-click crossfade

    vinyl_.prepare(sampleRate_);
    resampler_.prepare(sampleRate_);
    stems_.prepare(sampleRate_);
    fx_.prepare(sampleRate_);
    reset();
}

void ScratchDeck::reset() noexcept
{
    vinyl_.reset();
    resampler_.reset();
    stems_.reset();
    pitchSynth_.reset();
    fx_.reset();
    playheadSamples_ = 0.0;
    loopActive_ = false;
    activeLoopPad_ = -1;
    activeSliceLoopPad_ = -1;
    uiLoopActive_.store(false, std::memory_order_relaxed);
    uiLoopStartNorm_.store(0.0, std::memory_order_relaxed);
    uiLoopEndNorm_.store(0.0, std::memory_order_relaxed);
    uiActiveLoopPad_.store(-1, std::memory_order_relaxed);
    uiSliceLoopPad_.store(-1, std::memory_order_relaxed);
    cuePreviewing_ = false;
    slipReverseHeld_ = false;
    smoothLevel_ = channelLevel_;
    peakMeter_ = 0.0f;
    motionGain_ = 0.0f;
    dcPrevInL_ = dcPrevInR_ = dcPrevOutL_ = dcPrevOutR_ = 0.0f;
    lastDryL_ = lastDryR_ = jumpHoldL_ = jumpHoldR_ = 0.0f;
    jumpFadeRemaining_ = 0;
    hasSnappedSemitone_ = false;
    updateEffectiveRate();
}

void ScratchDeck::armJumpDeclick() noexcept
{
    if (std::abs(lastDryL_) + std::abs(lastDryR_) > 1e-5f)
    {
        jumpHoldL_ = lastDryL_;
        jumpHoldR_ = lastDryR_;
        jumpFadeRemaining_ = jumpFadeTotal_;
    }
}

void ScratchDeck::setSample(const std::shared_ptr<const LoadedSample>& sample)
{
    if (sample == nullptr || sample->numSamples <= 0)
        return;

    // Keep previous 3 samples alive in ring so audio thread never sees a dangling pointer
    sampleRingWrite_ = (sampleRingWrite_ + 1) % kSampleRingSize;
    sampleOwnerRing_[sampleRingWrite_] = sample;
    activeSample_.store(sample.get(), std::memory_order_release);

    hotCuesNorm_ = sample->defaultHotCues;
    tempCueNorm_ = 0.0;
    playheadSamples_ = 0.0;
    loopActive_ = false;
    activeLoopPad_ = -1;
    activeSliceLoopPad_ = -1;
    uiLoopActive_.store(false, std::memory_order_relaxed);
    uiLoopStartNorm_.store(0.0, std::memory_order_relaxed);
    uiLoopEndNorm_.store(0.0, std::memory_order_relaxed);
    uiActiveLoopPad_.store(-1, std::memory_order_relaxed);
    uiSliceLoopPad_.store(-1, std::memory_order_relaxed);
    fx_.setBpm(sample->bpm);
}

void ScratchDeck::applyPreset(const DeckPreset& preset, const std::shared_ptr<const LoadedSample>& sample)
{
    setPlaying(false, true);
    if (sample != nullptr && sample->numSamples > 0)
        setSample(sample);

    hotCuesNorm_ = preset.hotCues;
    tempCueNorm_ = std::clamp(preset.tempCueNorm, 0.0, 0.999);
    loopWholeTrack_ = preset.loopWholeTrack;

    // Pitch configuration
    setPitchMode(preset.pitchMode);
    setPitchRangePercent(preset.pitchRangePercent);
    setPitchOctaveRange(preset.pitchOctaveRange);
    setPitchSnapEnabled(preset.pitchSnapEnabled);
    setPitchScale(preset.pitchScale);
    setPitchPolarityInverted(preset.pitchPolarityInverted);
    setPitchNormalized(static_cast<float>(preset.initialPitchNormalized));

    // Vinyl / turntable physics
    auto vc = vinyl_.getConfig();
    vc.slipmatTightness = preset.slipmatTightness;
    vc.brakeTimeSec = preset.brakeTimeSec;
    vc.startTimeSec = preset.startTimeSec;
    vc.jogReverse = preset.jogReverse;
    vinyl_.setConfig(vc);

    // Mixer, Filter, Pad Bank, Stems & Pitch Synth
    setChannelLevel(preset.channelLevel);
    fx_.setFilterKnob(preset.filterKnob);
    fx_.setLowEqMode(preset.lowEqMode);
    fx_.setBpm(preset.bpm);
    setPadBank(preset.defaultPadBank);
    pitchSynth_.setPadIntervals(preset.pitchSynthSemitones);

    stems_.clearAllMutes();
    for (int i = 0; i < 4; ++i)
        stems_.setStemMuted(static_cast<StemIndex>(i), preset.stemMuted[static_cast<size_t>(i)]);
    if (preset.acapella)
        stems_.setAcapella(true);
    else if (preset.instrumental)
        stems_.setInstrumental(true);

    // Optional auto-locked single-pad slice loop on load, otherwise cue at tempCueNorm_
    if (preset.initialSliceLoopPad >= 0 && preset.initialSliceLoopPad < 4)
        triggerHotCueSliceLoop(preset.initialSliceLoopPad);
    else
        jumpToNormalizedPosition(tempCueNorm_, true);
}

std::shared_ptr<const LoadedSample> ScratchDeck::getCurrentSampleShared() const
{
    return sampleOwnerRing_[sampleRingWrite_];
}

void ScratchDeck::updateEffectiveRate() noexcept
{
    const double signedNorm = pitchPolarityInverted_ ? -pitchNormalized_ : pitchNormalized_;
    double pitchMult = 1.0;

    if (pitchMode_ == PitchMode::Octave)
    {
        const int maxSemis = std::clamp(pitchOctaveRange_, 1, 6) * 12;
        const double rawSemis = signedNorm * static_cast<double>(maxSemis);
        double finalSemis = rawSemis;
        if (pitchSnapEnabled_)
        {
            const int snapped = PitchQuantizer::snapSemitone(
                rawSemis, maxSemis, pitchScale_, lastSnappedSemitone_, hasSnappedSemitone_);
            lastSnappedSemitone_ = snapped;
            hasSnappedSemitone_ = true;
            finalSemis = static_cast<double>(snapped);
        }
        else
        {
            hasSnappedSemitone_ = false;
        }
        effectivePitchSemitones_ = finalSemis;
        pitchMult = PitchQuantizer::semitonesToRatio(finalSemis);
    }
    else
    {
        hasSnappedSemitone_ = false;
        effectivePitchSemitones_ = 0.0;
        pitchMult = std::max(0.0, 1.0 + signedNorm * (pitchRangePercent_ * 0.01));
    }

    uiEffectiveSemitones_.store(effectivePitchSemitones_, std::memory_order_relaxed);
    vinyl_.setTargetPitchRate(pitchMult * syncRatio_);
}

void ScratchDeck::setPlaying(bool playing, bool instant) noexcept
{
    vinyl_.setMotorRunning(playing, instant);
    uiPlaying_.store(playing, std::memory_order_relaxed);
}

void ScratchDeck::togglePlayPause() noexcept
{
    setPlaying(! vinyl_.isMotorRunning(), false);
}

void ScratchDeck::stutterPlay() noexcept
{
    jumpToNormalizedPosition(tempCueNorm_, false);
    setPlaying(true, true);
}

void ScratchDeck::handleCueButton(bool pressed) noexcept
{
    if (pressed)
    {
        // Pressing Cue exits any active single-pad slice loop cleanly
        if (activeSliceLoopPad_ >= 0)
        {
            loopActive_ = false;
            activeSliceLoopPad_ = -1;
            activeLoopPad_ = -1;
            uiLoopActive_.store(false, std::memory_order_relaxed);
            uiSliceLoopPad_.store(-1, std::memory_order_relaxed);
        }

        if (vinyl_.isMotorRunning() && ! cuePreviewing_)
        {
            setPlaying(false, true);
            jumpToNormalizedPosition(tempCueNorm_, true);
        }
        else
        {
            // Preview from cue while held
            jumpToNormalizedPosition(tempCueNorm_, false);
            cuePreviewing_ = true;
            setPlaying(true, true);
        }
    }
    else if (cuePreviewing_)
    {
        cuePreviewing_ = false;
        setPlaying(false, true);
        jumpToNormalizedPosition(tempCueNorm_, true);
    }
}

void ScratchDeck::triggerHotCue(int cueIndex, bool setIfEmpty, bool exitSliceLoop) noexcept
{
    if (cueIndex < 0 || cueIndex >= 4)
        return;

    const auto* sample = activeSample_.load(std::memory_order_acquire);
    if (sample == nullptr || sample->numSamples <= 0)
        return;

    // Clicking/pressing any sample pad exits an active single-pad slice loop!
    if (exitSliceLoop && activeSliceLoopPad_ >= 0)
    {
        loopActive_ = false;
        activeSliceLoopPad_ = -1;
        activeLoopPad_ = -1;
        uiLoopActive_.store(false, std::memory_order_relaxed);
        uiSliceLoopPad_.store(-1, std::memory_order_relaxed);
    }

    auto& cueNorm = hotCuesNorm_[static_cast<size_t>(cueIndex)];
    if (cueNorm < 0.0 && setIfEmpty)
    {
        cueNorm = std::clamp(playheadSamples_ / static_cast<double>(sample->numSamples), 0.0, 0.9999);
    }
    else if (cueNorm >= 0.0)
    {
        armJumpDeclick();
        lastActiveCue_ = cueIndex;
        tempCueNorm_ = cueNorm;
        playheadSamples_ = cueNorm * static_cast<double>(sample->numSamples);
        vinyl_.setAnchoredPhase(0.0, true);
        resampler_.reset();
    }
}

void ScratchDeck::triggerHotCueSliceLoop(int cueIndex) noexcept
{
    if (cueIndex < 0 || cueIndex >= 4)
        return;

    const auto* sample = activeSample_.load(std::memory_order_acquire);
    if (sample == nullptr || sample->numSamples <= 0)
        return;

    // Resolve start boundary for pad `cueIndex` (fall back to even quarter slice if unset)
    auto& cueNorm = hotCuesNorm_[static_cast<size_t>(cueIndex)];
    if (cueNorm < 0.0)
        cueNorm = std::clamp(static_cast<double>(cueIndex) * 0.25, 0.0, 0.95);
    const double startNorm = std::clamp(cueNorm, 0.0, 0.995);

    // Slice end is the next hot cue strictly after startNorm, or end-of-sample (1.0)
    double endNorm = 1.0;
    for (int i = 0; i < 4; ++i)
    {
        const double other = hotCuesNorm_[static_cast<size_t>(i)];
        if (other > startNorm + 1e-3 && other < endNorm)
            endNorm = other;
    }

    const double totalLen = static_cast<double>(sample->numSamples);
    loopStartSamples_ = startNorm * totalLen;
    loopEndSamples_ = std::max(loopStartSamples_ + 64.0, endNorm * totalLen);
    if (loopEndSamples_ > totalLen)
        loopEndSamples_ = totalLen;

    loopActive_ = true;
    activeLoopPad_ = -1;
    activeSliceLoopPad_ = cueIndex;
    lastActiveCue_ = cueIndex;
    tempCueNorm_ = startNorm;

    uiLoopActive_.store(true, std::memory_order_relaxed);
    uiLoopStartNorm_.store(loopStartSamples_ / totalLen, std::memory_order_relaxed);
    uiLoopEndNorm_.store(loopEndSamples_ / totalLen, std::memory_order_relaxed);
    uiSliceLoopPad_.store(cueIndex, std::memory_order_relaxed);

    armJumpDeclick();
    playheadSamples_ = loopStartSamples_;
    vinyl_.setAnchoredPhase(0.0, true);
    resampler_.reset();
}

void ScratchDeck::clearHotCue(int cueIndex) noexcept
{
    if (cueIndex >= 0 && cueIndex < 4)
        hotCuesNorm_[static_cast<size_t>(cueIndex)] = -1.0;
}

void ScratchDeck::jumpToNormalizedPosition(double norm01, bool resetObserver) noexcept
{
    const auto* sample = activeSample_.load(std::memory_order_acquire);
    if (sample == nullptr || sample->numSamples <= 0)
        return;

    armJumpDeclick();
    playheadSamples_ = std::clamp(norm01, 0.0, 0.999999) * static_cast<double>(sample->numSamples);
    if (resetObserver)
        resampler_.reset();
}

void ScratchDeck::triggerFaderStart() noexcept
{
    triggerHotCue(lastActiveCue_, false, false);
    if (! vinyl_.isMotorRunning())
        setPlaying(true, true);
}

void ScratchDeck::setJogTouch(bool touched) noexcept
{
    vinyl_.setTouched(touched);
    uiTouched_.store(touched, std::memory_order_relaxed);
}

void ScratchDeck::addJogTicks(double ticks) noexcept
{
    vinyl_.addRelativeTicks(ticks);
}

void ScratchDeck::setAnchoredPhase01(double phase01) noexcept
{
    vinyl_.setAnchoredPhase(phase01, false);
}

void ScratchDeck::addRimNudge(double ticks) noexcept
{
    vinyl_.addRimNudge(ticks);
}

void ScratchDeck::setPitchNormalized(float normMinus1To1) noexcept
{
    pitchNormalized_ = std::clamp(static_cast<double>(normMinus1To1), -1.0, 1.0);
    uiPitchNormalized_.store(pitchNormalized_, std::memory_order_relaxed);
    updateEffectiveRate();
}

void ScratchDeck::cyclePitchRange() noexcept
{
    if (pitchRangePercent_ < 12.0)
        pitchRangePercent_ = 16.0;
    else if (pitchRangePercent_ < 30.0)
        pitchRangePercent_ = 50.0;
    else if (pitchRangePercent_ < 75.0)
        pitchRangePercent_ = 100.0;
    else
        pitchRangePercent_ = 8.0;

    uiPitchRangePercent_.store(pitchRangePercent_, std::memory_order_relaxed);
    updateEffectiveRate();
}

void ScratchDeck::setPitchRangePercent(double pct) noexcept
{
    pitchRangePercent_ = std::clamp(pct, 4.0, 100.0);
    uiPitchRangePercent_.store(pitchRangePercent_, std::memory_order_relaxed);
    updateEffectiveRate();
}

void ScratchDeck::setPitchMode(PitchMode mode) noexcept
{
    if (pitchMode_ != mode)
    {
        pitchMode_ = mode;
        hasSnappedSemitone_ = false;
        uiPitchMode_.store(static_cast<uint8_t>(mode), std::memory_order_relaxed);
        updateEffectiveRate();
    }
}

void ScratchDeck::setPitchOctaveRange(int octaves1To6) noexcept
{
    const int clamped = std::clamp(octaves1To6, 1, 6);
    if (pitchOctaveRange_ != clamped)
    {
        pitchOctaveRange_ = clamped;
        hasSnappedSemitone_ = false;
        uiPitchOctaveRange_.store(clamped, std::memory_order_relaxed);
        updateEffectiveRate();
    }
}

void ScratchDeck::setPitchSnapEnabled(bool enabled) noexcept
{
    if (pitchSnapEnabled_ != enabled)
    {
        pitchSnapEnabled_ = enabled;
        hasSnappedSemitone_ = false;
        uiPitchSnapEnabled_.store(enabled, std::memory_order_relaxed);
        updateEffectiveRate();
    }
}

void ScratchDeck::setPitchScale(PitchScale scale) noexcept
{
    if (pitchScale_ != scale)
    {
        pitchScale_ = scale;
        hasSnappedSemitone_ = false;
        uiPitchScale_.store(static_cast<uint8_t>(scale), std::memory_order_relaxed);
        updateEffectiveRate();
    }
}

void ScratchDeck::setPitchPolarityInverted(bool inverted) noexcept
{
    if (pitchPolarityInverted_ != inverted)
    {
        pitchPolarityInverted_ = inverted;
        hasSnappedSemitone_ = false;
        uiPitchPolarityInverted_.store(inverted, std::memory_order_relaxed);
        updateEffectiveRate();
    }
}

void ScratchDeck::syncToBpm(double masterBpm) noexcept
{
    const auto* sample = activeSample_.load(std::memory_order_acquire);
    if (sample == nullptr || sample->bpm <= 10.0 || masterBpm <= 10.0)
        return;

    syncRatio_ = std::clamp(masterBpm / sample->bpm, 0.5, 2.0);
    fx_.setBpm(masterBpm);
    updateEffectiveRate();
}

void ScratchDeck::toggleAutoLoop(int padIndex) noexcept
{
    if (padIndex < 0 || padIndex >= 4)
        return;

    const auto* sample = activeSample_.load(std::memory_order_acquire);
    if (sample == nullptr || sample->numSamples <= 0)
        return;

    if (loopActive_ && activeLoopPad_ == padIndex)
    {
        loopActive_ = false;
        activeLoopPad_ = -1;
        activeSliceLoopPad_ = -1;
        uiLoopActive_.store(false, std::memory_order_relaxed);
        uiSliceLoopPad_.store(-1, std::memory_order_relaxed);
        return;
    }

    // Small: 1/8, 1/4, 1/2, 1 beat | Normal: 1/4, 1/2, 1, 4 beats | Large: 1, 2, 4, 8 beats
    static constexpr std::array<std::array<double, 4>, 3> kBeatLengths {{
        { 0.125, 0.25, 0.5, 1.0 },
        { 0.25,  0.5,  1.0, 4.0 },
        { 1.0,   2.0,  4.0, 8.0 }
    }};

    const double beats = kBeatLengths[static_cast<size_t>(std::clamp(loopBank_, 0, 2))][static_cast<size_t>(padIndex)];
    const double beatSamples = (60.0 / std::max(40.0, sample->bpm)) * sample->sampleRate;
    const double loopLen = std::clamp(beats * beatSamples, 256.0, static_cast<double>(sample->numSamples));

    loopStartSamples_ = playheadSamples_;
    loopEndSamples_ = loopStartSamples_ + loopLen;
    if (loopEndSamples_ > static_cast<double>(sample->numSamples))
    {
        loopEndSamples_ = static_cast<double>(sample->numSamples);
        loopStartSamples_ = std::max(0.0, loopEndSamples_ - loopLen);
    }

    loopActive_ = true;
    activeLoopPad_ = padIndex;
    activeSliceLoopPad_ = -1;
    const double totalLen = static_cast<double>(sample->numSamples);
    uiLoopActive_.store(true, std::memory_order_relaxed);
    uiLoopStartNorm_.store(loopStartSamples_ / totalLen, std::memory_order_relaxed);
    uiLoopEndNorm_.store(loopEndSamples_ / totalLen, std::memory_order_relaxed);
    uiActiveLoopPad_.store(padIndex, std::memory_order_relaxed);
    uiSliceLoopPad_.store(-1, std::memory_order_relaxed);
}

void ScratchDeck::cycleLoopBank() noexcept
{
    loopBank_ = (loopBank_ + 1) % 3;
}

void ScratchDeck::cyclePadBank() noexcept
{
    // Cycle cleanly through the 4 MixTrack Go hardware Pad Mode pages:
    // LED 1: HotCues -> LED 2: LoopsGo -> LED 3: PadFxGo -> LED 4: Stems -> HotCues
    switch (activePadBank_)
    {
        case PadBank::HotCues:    activePadBank_ = PadBank::LoopsGo; break;
        case PadBank::LoopsGo:    activePadBank_ = PadBank::PadFxGo; break;
        case PadBank::PadFxGo:    activePadBank_ = PadBank::Stems; break;
        case PadBank::PitchSynth: activePadBank_ = PadBank::Stems; break;
        case PadBank::Stems:      activePadBank_ = PadBank::HotCues; break;
    }
}

void ScratchDeck::handlePadFx(int padIndex, bool pressed, bool shifted) noexcept
{
    switch (padIndex)
    {
        case 0:
            // Pad 1: Transformer Gate (normal = manual kill, shifted = 1/16 BPM chopper!)
            fx_.setTransformerGate(pressed, shifted);
            break;
        case 1:
            // Pad 2: Dub Echo 1/2 beat (shifted = Echo-Out!)
            fx_.setDubEcho(pressed, shifted);
            break;
        case 2:
            // Pad 3: Vinyl Brake
            vinyl_.triggerBrake(pressed);
            break;
        case 3:
            // Pad 4: Slip-Reverse (normal) / Lo-Fi Vinyl Crackle (shifted)
            if (shifted)
                fx_.setLofiCrackle(pressed);
            else
            {
                slipReverseHeld_ = pressed;
                vinyl_.setSlipReverse(pressed);
            }
            break;
        default:
            break;
    }
}

void ScratchDeck::setChannelLevel(float level01) noexcept
{
    channelLevel_ = std::clamp(level01, 0.0f, 1.5f);
    uiChannelLevel_.store(channelLevel_, std::memory_order_relaxed);
}

void ScratchDeck::processSample(float& outL, float& outR) noexcept
{
    const auto* sample = activeSample_.load(std::memory_order_acquire);
    if (sample == nullptr || sample->numSamples <= 0)
    {
        outL = 0.0f;
        outR = 0.0f;
        return;
    }

    updateEffectiveRate();
    const double vel = vinyl_.processSample();
    const double synthMult = pitchSynth_.getPitchRatio();
    const double srcRateRatio = sample->sampleRate / sampleRate_;
    const double step = vel * synthMult * srcRateRatio;

    // Velocity-proportional analog-vinyl motion envelope:
    // Smoothstep across [0.0 .. 0.05] speed + asymmetric 1.2 ms attack / 5.5 ms release
    // eliminates abrupt non-zero-to-zero clipping clicks whenever the platter stops!
    // When motor is intentionally playing at deep sub-octave rates (-4..-6 oct = 0.0156x),
    // lower the motion threshold so deep sub-octave melodies remain full volume.
    const bool playingDeepOctave = vinyl_.isMotorRunning() && ! vinyl_.isTouched()
                                   && vinyl_.getTargetPitchRate() > 0.005;
    const double motionThreshold = playingDeepOctave ? 0.005 : 0.05;
    const float t = static_cast<float>(std::clamp(std::abs(vel) / motionThreshold, 0.0, 1.0));
    const float targetMotionGain = t * t * (3.0f - 2.0f * t);
    const float motionCoeff = (targetMotionGain > motionGain_) ? motionAttackCoeff_ : motionReleaseCoeff_;
    motionGain_ += (targetMotionGain - motionGain_) * motionCoeff;
    if (targetMotionGain <= 0.0f && motionGain_ < 1e-5f)
        motionGain_ = 0.0f;

    float dryL = 0.0f;
    float dryR = 0.0f;

    // Continue sampling cleanly through the entire deceleration tail until motionGain_ reaches 0
    if (motionGain_ > 1e-5f || std::abs(vel) > 1e-5)
    {
        const double absSpeed = std::abs(step);
        if (sample->hasFourStems)
        {
            std::array<float, 4> sL {};
            std::array<float, 4> sR {};
            for (size_t s = 0; s < 4; ++s)
            {
                const auto& buf = sample->stems[s];
                const float* pL = buf.getReadPointer(0);
                const float* pR = buf.getNumChannels() > 1 ? buf.getReadPointer(1) : pL;
                sL[s] = ScratchResampler::sampleCubicHermite(pL, sample->numSamples, playheadSamples_, loopWholeTrack_);
                sR[s] = ScratchResampler::sampleCubicHermite(pR, sample->numSamples, playheadSamples_, loopWholeTrack_);
            }
            stems_.processFourStems(sL, sR, dryL, dryR);
        }
        else
        {
            const float* pL = sample->master.getReadPointer(0);
            const float* pR = sample->master.getNumChannels() > 1 ? sample->master.getReadPointer(1) : pL;
            float rawL = 0.0f;
            float rawR = 0.0f;
            resampler_.processStereo(pL, pR, sample->numSamples, playheadSamples_, absSpeed, loopWholeTrack_, rawL, rawR);
            stems_.processStereoFallback(rawL, rawR, dryL, dryR);
        }

        dryL *= motionGain_;
        dryR *= motionGain_;

        playheadSamples_ += step;

        const double len = static_cast<double>(sample->numSamples);
        if (loopActive_ && loopEndSamples_ > loopStartSamples_ + 16.0)
        {
            if (playheadSamples_ >= loopEndSamples_)
            {
                armJumpDeclick();
                playheadSamples_ = loopStartSamples_ + std::fmod(playheadSamples_ - loopStartSamples_, loopEndSamples_ - loopStartSamples_);
            }
            else if (playheadSamples_ < loopStartSamples_)
            {
                armJumpDeclick();
                playheadSamples_ = loopEndSamples_ - std::fmod(loopStartSamples_ - playheadSamples_, loopEndSamples_ - loopStartSamples_);
            }
        }
        else if (loopWholeTrack_)
        {
            if (playheadSamples_ >= len)
                playheadSamples_ = std::fmod(playheadSamples_, len);
            else if (playheadSamples_ < 0.0)
                playheadSamples_ = len + std::fmod(playheadSamples_, len);
        }
        else
        {
            if (playheadSamples_ >= len)
            {
                playheadSamples_ = len - 1.0;
                setPlaying(false, true);
            }
            else if (playheadSamples_ < 0.0)
            {
                playheadSamples_ = 0.0;
            }
        }
    }

    // Smooth 3 ms micro-crossfade across sudden hot-cue / needle-drop jumps
    if (jumpFadeRemaining_ > 0)
    {
        const float fade = static_cast<float>(jumpFadeRemaining_) / static_cast<float>(jumpFadeTotal_);
        dryL = dryL * (1.0f - fade) + jumpHoldL_ * fade;
        dryR = dryR * (1.0f - fade) + jumpHoldR_ * fade;
        --jumpFadeRemaining_;
    }

    // 16 Hz phono DC blocker prevents ultra-slow scrubbing from sitting on a DC offset
    const float dcOutL = dryL - dcPrevInL_ + dcBlockerR_ * dcPrevOutL_;
    const float dcOutR = dryR - dcPrevInR_ + dcBlockerR_ * dcPrevOutR_;
    dcPrevInL_ = dryL;
    dcPrevInR_ = dryR;
    dcPrevOutL_ = dcOutL;
    dcPrevOutR_ = dcOutR;
    dryL = dcOutL;
    dryR = dcOutR;

    lastDryL_ = dryL;
    lastDryR_ = dryR;

    // Run BattleFXRack (Filter / Low-EQ, Transformer Gate, Dub Echo, Fade FX, Crackle)
    fx_.processSample(dryL, dryR);

    smoothLevel_ += (channelLevel_ - smoothLevel_) * 0.005f;
    outL = dryL * smoothLevel_;
    outR = dryR * smoothLevel_;

    const float instPeak = std::max(std::abs(outL), std::abs(outR));
    peakMeter_ = std::max(instPeak, peakMeter_ * 0.9994f);

    uiPlayheadNorm_.store(playheadSamples_ / static_cast<double>(sample->numSamples), std::memory_order_relaxed);
    uiAngleRad_.store(vinyl_.getPlatterAngleRad(), std::memory_order_relaxed);
    uiVelocity_.store(vel, std::memory_order_relaxed);
    uiPeak_.store(peakMeter_, std::memory_order_relaxed);
    uiPlaying_.store(vinyl_.isMotorRunning(), std::memory_order_relaxed);
    uiTouched_.store(vinyl_.isTouched(), std::memory_order_relaxed);
}

ScratchDeck::UiSnapshot ScratchDeck::getUiSnapshot() const noexcept
{
    UiSnapshot snap {};
    snap.playheadNorm = uiPlayheadNorm_.load(std::memory_order_relaxed);
    snap.platterAngleRad = uiAngleRad_.load(std::memory_order_relaxed);
    snap.currentVelocity = uiVelocity_.load(std::memory_order_relaxed);
    snap.pitchRangePercent = uiPitchRangePercent_.load(std::memory_order_relaxed);
    snap.pitchNormalized = uiPitchNormalized_.load(std::memory_order_relaxed);
    snap.pitchPolarityInverted = uiPitchPolarityInverted_.load(std::memory_order_relaxed);
    snap.signedPitchNormalized = snap.pitchPolarityInverted ? -snap.pitchNormalized : snap.pitchNormalized;
    snap.effectivePitchSemitones = uiEffectiveSemitones_.load(std::memory_order_relaxed);
    snap.pitchMode = static_cast<PitchMode>(uiPitchMode_.load(std::memory_order_relaxed));
    snap.pitchOctaveRange = uiPitchOctaveRange_.load(std::memory_order_relaxed);
    snap.pitchSnapEnabled = uiPitchSnapEnabled_.load(std::memory_order_relaxed);
    snap.pitchScale = static_cast<PitchScale>(uiPitchScale_.load(std::memory_order_relaxed));
    const auto* sample = activeSample_.load(std::memory_order_acquire);
    snap.bpm = (sample != nullptr) ? sample->bpm : 92.0;
    snap.peakLevel = uiPeak_.load(std::memory_order_relaxed);
    snap.channelLevel = uiChannelLevel_.load(std::memory_order_relaxed);
    snap.filterKnob = fx_.getFilterKnob();
    snap.lowEqMode = fx_.isLowEqMode();
    snap.playing = uiPlaying_.load(std::memory_order_relaxed);
    snap.touched = uiTouched_.load(std::memory_order_relaxed);
    snap.loopWholeTrack = loopWholeTrack_;
    snap.loopActive = uiLoopActive_.load(std::memory_order_relaxed);
    snap.loopStartNorm = uiLoopStartNorm_.load(std::memory_order_relaxed);
    snap.loopEndNorm = uiLoopEndNorm_.load(std::memory_order_relaxed);
    snap.activeLoopPad = uiActiveLoopPad_.load(std::memory_order_relaxed);
    snap.sliceLoopPad = uiSliceLoopPad_.load(std::memory_order_relaxed);
    snap.acapella = stems_.isAcapellaActive();
    snap.instrumental = stems_.isInstrumentalActive();
    snap.pflActive = pflEnabled_;
    snap.activePadBank = activePadBank_;
    snap.hotCues = hotCuesNorm_;
    for (size_t i = 0; i < 4; ++i)
        snap.stemMuted[i] = stems_.isStemMuted(static_cast<StemIndex>(i));
    snap.activeSynthSemitone = pitchSynth_.getActiveSemitone();
    snap.synthActive = pitchSynth_.isActive();
    return snap;
}

} // namespace miniscratch
