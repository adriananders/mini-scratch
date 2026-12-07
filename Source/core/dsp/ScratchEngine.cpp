// SPDX-License-Identifier: GPL-3.0-or-later
#include "ScratchEngine.h"

#include <algorithm>
#include <cmath>

namespace miniscratch
{

namespace
{
constexpr double kTwoPi = 6.28318530717958647692;
} // namespace

void ScratchEngine::prepare(double sampleRate, int /*maxBlockSize*/) noexcept
{
    sampleRate_ = std::max(8000.0, sampleRate);
    decks_[0].prepare(sampleRate_);
    decks_[1].prepare(sampleRate_);
    crossfader_.prepare(sampleRate_);
    training_.prepare(sampleRate_);
    smoothMainLevel_ = mainLevel_.load(std::memory_order_relaxed);
    smoothCueLevel_ = cueLevel_.load(std::memory_order_relaxed);
}

void ScratchEngine::reset() noexcept
{
    decks_[0].reset();
    decks_[1].reset();
    crossfader_.reset();
    training_.reset();
    hwQueue_.clear();
}

void ScratchEngine::loadDefaultStarterSamples()
{
    decks_[0].setSample(SampleCache::createStarterScratchSentence(sampleRate_));
    decks_[1].setSample(SampleCache::createStarterBoomBapLooper(sampleRate_, 92.0));
    decks_[0].setLoopWholeTrack(true);
    decks_[1].setLoopWholeTrack(true);
    // Both decks start paused on launch in Hot Cues bank (so Shift+Pad slice looping works on both!)
    decks_[0].setPadBank(PadBank::HotCues);
    decks_[1].setPadBank(PadBank::HotCues);
    decks_[0].setPlaying(false, true);
    decks_[1].setPlaying(false, true);
}

void ScratchEngine::applyConfig(const AppConfig& cfg) noexcept
{
    crossfader_.setConfig(cfg.crossfader);
    decks_[0].vinyl().setConfig(cfg.vinyl);
    decks_[1].vinyl().setConfig(cfg.vinyl);
    decks_[0].setPitchRangePercent(cfg.pitchRangePercent);
    decks_[1].setPitchRangePercent(cfg.pitchRangePercent);
    topology_ = cfg.topology;
    flipMode_.store(cfg.flipMode, std::memory_order_relaxed);
}

AppConfig ScratchEngine::exportConfig() const noexcept
{
    AppConfig cfg {};
    cfg.crossfader = crossfader_.getConfig();
    cfg.vinyl = decks_[0].vinyl().getConfig();
    cfg.topology = topology_;
    cfg.flipMode = flipMode_.load(std::memory_order_relaxed);
    cfg.pitchRangePercent = decks_[0].getUiSnapshot().pitchRangePercent;
    return cfg;
}

void ScratchEngine::setHostBpm(double bpm) noexcept
{
    if (bpm >= 40.0 && bpm <= 220.0)
    {
        hostBpm_ = bpm;
        decks_[0].fx().setBpm(bpm);
        decks_[1].fx().setBpm(bpm);
        training_.setBpm(bpm);
    }
}

void ScratchEngine::setMainLevel(float level01) noexcept
{
    mainLevel_.store(std::clamp(level01, 0.0f, 1.5f), std::memory_order_relaxed);
}

void ScratchEngine::setCueLevel(float level01) noexcept
{
    cueLevel_.store(std::clamp(level01, 0.0f, 1.5f), std::memory_order_relaxed);
}

void ScratchEngine::triggerPflAudioCue(int beepCount, float freqHz) noexcept
{
    cueBeepFreq_.store(std::clamp(freqHz, 220.0f, 3000.0f), std::memory_order_relaxed);
    cueBeepCount_.store(std::clamp(beepCount, 1, 5), std::memory_order_release);
}

void ScratchEngine::triggerMainAudioCue(int beepCount, float freqHz) noexcept
{
    mainBeepFreq_.store(std::clamp(freqHz, 220.0f, 3000.0f), std::memory_order_relaxed);
    mainBeepCount_.store(std::clamp(beepCount, 1, 5), std::memory_order_release);
}

void ScratchEngine::startPreview(const std::shared_ptr<const LoadedSample>& sample, double startNorm)
{
    if (sample == nullptr || sample->numSamples <= 0)
        return;

    previewRingWrite_ = (previewRingWrite_ + 1) % kPreviewRingSize;
    previewOwnerRing_[previewRingWrite_] = sample;
    previewSample_.store(sample.get(), std::memory_order_release);
    previewStartNorm_.store(std::clamp(startNorm, 0.0, 0.99), std::memory_order_relaxed);
    previewTriggerGen_.fetch_add(1u, std::memory_order_acq_rel);
    previewActive_.store(true, std::memory_order_release);
}

void ScratchEngine::stopPreview() noexcept
{
    previewActive_.store(false, std::memory_order_release);
}

int ScratchEngine::mapLogicalDeck(uint8_t rawDeck) const noexcept
{
    const int d = (rawDeck == 0) ? 0 : 1;
    return flipMode_.load(std::memory_order_relaxed) ? (1 - d) : d;
}

float ScratchEngine::processAudioCueBeep() noexcept
{
    if (cueBeepSamplesLeft_ <= 0 && cueBeepPauseSamples_ <= 0)
    {
        const int pending = cueBeepCount_.load(std::memory_order_acquire);
        if (pending > 0)
        {
            cueBeepCount_.store(pending - 1, std::memory_order_release);
            cueBeepSamplesLeft_ = static_cast<int>(sampleRate_ * 0.065);
            cueBeepPauseSamples_ = static_cast<int>(sampleRate_ * 0.055);
            cueBeepPhase_ = 0.0;
        }
    }

    if (cueBeepSamplesLeft_ > 0)
    {
        const float freq = cueBeepFreq_.load(std::memory_order_relaxed);
        const float sample = static_cast<float>(std::sin(cueBeepPhase_) * 0.22);
        cueBeepPhase_ += (kTwoPi * static_cast<double>(freq)) / sampleRate_;
        --cueBeepSamplesLeft_;
        return sample;
    }

    if (cueBeepPauseSamples_ > 0)
        --cueBeepPauseSamples_;

    return 0.0f;
}

float ScratchEngine::processMainCueBeep() noexcept
{
    if (mainBeepSamplesLeft_ <= 0 && mainBeepPauseSamples_ <= 0)
    {
        const int pending = mainBeepCount_.load(std::memory_order_acquire);
        if (pending > 0)
        {
            mainBeepCount_.store(pending - 1, std::memory_order_release);
            mainBeepSamplesLeft_ = static_cast<int>(sampleRate_ * 0.075);
            mainBeepPauseSamples_ = static_cast<int>(sampleRate_ * 0.055);
            mainBeepPhase_ = 0.0;
        }
    }

    if (mainBeepSamplesLeft_ > 0)
    {
        const float freq = mainBeepFreq_.load(std::memory_order_relaxed);
        const float sample = static_cast<float>(std::sin(mainBeepPhase_) * 0.22);
        mainBeepPhase_ += (kTwoPi * static_cast<double>(freq)) / sampleRate_;
        --mainBeepSamplesLeft_;
        return sample;
    }

    if (mainBeepPauseSamples_ > 0)
        --mainBeepPauseSamples_;

    return 0.0f;
}

void ScratchEngine::processPreviewSample(float& outL, float& outR) noexcept
{
    outL = 0.0f;
    outR = 0.0f;

    const auto* sample = previewSample_.load(std::memory_order_acquire);
    const bool active = previewActive_.load(std::memory_order_acquire) && (sample != nullptr) && (sample->numSamples > 0);

    const uint32_t gen = previewTriggerGen_.load(std::memory_order_acquire);
    if (gen != lastPreviewGen_)
    {
        lastPreviewGen_ = gen;
        if (sample != nullptr && sample->numSamples > 0)
            previewPlayhead_ = previewStartNorm_.load(std::memory_order_relaxed) * static_cast<double>(sample->numSamples);
        else
            previewPlayhead_ = 0.0;
    }

    const float targetGain = active ? 0.80f : 0.0f;
    previewGain_ += (targetGain - previewGain_) * 0.008f;
    if (! active && previewGain_ < 1e-4f)
    {
        previewGain_ = 0.0f;
        return;
    }

    if (sample == nullptr || sample->numSamples <= 0)
        return;

    const float* pL = sample->master.getReadPointer(0);
    const float* pR = (sample->master.getNumChannels() > 1) ? sample->master.getReadPointer(1) : pL;
    outL = ScratchResampler::sampleCubicHermite(pL, sample->numSamples, previewPlayhead_, true) * previewGain_;
    outR = ScratchResampler::sampleCubicHermite(pR, sample->numSamples, previewPlayhead_, true) * previewGain_;

    previewPlayhead_ += sample->sampleRate / sampleRate_;
    const double len = static_cast<double>(sample->numSamples);
    if (previewPlayhead_ >= len)
        previewPlayhead_ = std::fmod(previewPlayhead_, len);
}

bool ScratchEngine::applyDeckMotionAndTransport(ScratchDeck& d, const ControlEvent& evt) noexcept
{
    switch (evt.id)
    {
        case ControlId::JogTouch:
            d.setJogTouch(evt.intValue != 0);
            return true;
        case ControlId::JogDeltaTicks:
            d.addJogTicks(static_cast<double>(evt.intValue));
            return true;
        case ControlId::JogAbsPhase14:
            d.setAnchoredPhase01(static_cast<double>(std::clamp(evt.intValue, 0, 16383)) / 16384.0);
            return true;
        case ControlId::JogNudgeRim:
            d.addRimNudge(static_cast<double>(evt.intValue));
            return true;
        case ControlId::JogReverseToggle:
        {
            auto cfg = d.vinyl().getConfig();
            cfg.jogReverse = ! cfg.jogReverse;
            d.vinyl().setConfig(cfg);
            triggerPflAudioCue(cfg.jogReverse ? 2 : 1, 740.0f);
            return true;
        }
        case ControlId::PlayPause:
            d.togglePlayPause();
            return true;
        case ControlId::StutterPlay:
            d.stutterPlay();
            return true;
        case ControlId::CueButton:
            d.handleCueButton(evt.intValue != 0);
            return true;
        case ControlId::SyncButton:
            d.syncToBpm(hostBpm_);
            return true;
        case ControlId::PitchFader:
            d.setPitchNormalized(evt.floatValue);
            return true;
        case ControlId::PitchRangeCycle:
            d.cyclePitchRange();
            triggerPflAudioCue(2, 1175.0f);
            return true;
        case ControlId::KeylockToggle:
            return true;
        case ControlId::GrooveAnchorSync:
            d.jumpToNormalizedPosition(static_cast<double>(evt.floatValue), true);
            return true;
        default:
            return false;
    }
}

bool ScratchEngine::applyDeckPadsAndStems(ScratchDeck& d,
                                          const ControlEvent& evt,
                                          bool pressed,
                                          bool shifted) noexcept
{
    switch (evt.id)
    {
        case ControlId::PadModeCycle:
            d.cyclePadBank();
            return true;
        case ControlId::PadModeSelect:
            d.setPadBank(static_cast<PadBank>(std::clamp(evt.intValue, 0, 4)));
            return true;
        case ControlId::HotCueTrigger:
            d.triggerHotCue(evt.intValue, true);
            return true;
        case ControlId::HotCueSliceLoop:
            d.triggerHotCueSliceLoop(evt.intValue);
            return true;
        case ControlId::HotCueClear:
            d.clearHotCue(evt.intValue);
            return true;
        case ControlId::AutoLoopToggle:
            d.toggleAutoLoop(evt.intValue);
            return true;
        case ControlId::LoopBankShift:
            d.cycleLoopBank();
            return true;
        case ControlId::PadFxGate:
            d.handlePadFx(evt.intValue, pressed, shifted);
            return true;
        case ControlId::PitchSynthNote:
            d.pitchSynth().triggerSemitone(evt.intValue, pressed);
            return true;
        case ControlId::AcapellaToggle:
            d.stems().toggleAcapella();
            return true;
        case ControlId::InstrumentalToggle:
            d.stems().toggleInstrumental();
            return true;
        case ControlId::StemMuteToggle:
            if (shifted)
                d.stems().soloStem(static_cast<StemIndex>(std::clamp(evt.intValue, 0, 3)));
            else
                d.stems().toggleStemMute(static_cast<StemIndex>(std::clamp(evt.intValue, 0, 3)));
            return true;
        case ControlId::StemGain:
            d.stems().setStemGain(static_cast<StemIndex>(std::clamp(evt.intValue, 0, 3)), evt.floatValue);
            return true;
        default:
            return false;
    }
}

bool ScratchEngine::applyMixerEvent(ScratchDeck& d, const ControlEvent& evt) noexcept
{
    switch (evt.id)
    {
        case ControlId::CrossfaderPos:
            crossfader_.setRawPosition(evt.floatValue);
            return true;
        case ControlId::ChannelLevel:
            d.setChannelLevel(evt.floatValue);
            return true;
        case ControlId::MainLevel:
            setMainLevel(evt.floatValue);
            return true;
        case ControlId::CueLevel:
            setCueLevel(evt.floatValue);
            return true;
        case ControlId::FilterOrLowEq:
            d.fx().setFilterKnob(evt.floatValue);
            return true;
        case ControlId::FilterModeToggle:
            d.fx().setLowEqMode(! d.fx().isLowEqMode());
            return true;
        case ControlId::PflCueToggle:
            d.togglePfl();
            return true;
        case ControlId::FadeFxToggle:
        {
            const bool armed = ! decks_[0].fx().isFadeFxArmed();
            decks_[0].fx().setFadeFxArmed(armed);
            decks_[1].fx().setFadeFxArmed(armed);
            return true;
        }
        case ControlId::FadeFxCyclePreset:
            decks_[0].fx().cycleFadeFxPreset();
            decks_[1].fx().setFadeFxPreset(decks_[0].fx().getFadeFxPreset());
            triggerPflAudioCue(static_cast<int>(decks_[0].fx().getFadeFxPreset()) + 1, 1046.0f);
            return true;
        case ControlId::FadeFxDepth:
            decks_[0].fx().setFadeFxSweepAmount(evt.floatValue);
            decks_[1].fx().setFadeFxSweepAmount(evt.floatValue);
            return true;
        default:
            return false;
    }
}

void ScratchEngine::applyModeAndLibraryEvent(ScratchDeck& d, int dIdx, const ControlEvent& evt) noexcept
{
    switch (evt.id)
    {
        case ControlId::HamsterToggle:
        {
            auto cfg = crossfader_.getConfig();
            cfg.hamster = ! cfg.hamster;
            crossfader_.setConfig(cfg);
            triggerPflAudioCue(cfg.hamster ? 2 : 1, 660.0f);
            break;
        }
        case ControlId::DualCutToggle:
        {
            auto cfg = crossfader_.getConfig();
            cfg.mixMode = ! cfg.mixMode;
            crossfader_.setConfig(cfg);
            triggerPflAudioCue(cfg.mixMode ? 2 : 1, 880.0f);
            break;
        }
        case ControlId::CutInLag:
        {
            auto cfg = crossfader_.getConfig();
            cfg.cutInLag = std::clamp(evt.floatValue, 0.005f, 0.50f);
            crossfader_.setConfig(cfg);
            break;
        }
        case ControlId::CutBeatToggle:
        {
            auto cfg = crossfader_.getConfig();
            cfg.cutBeat = ! cfg.cutBeat;
            crossfader_.setConfig(cfg);
            break;
        }
        case ControlId::FaderStartToggle:
        {
            auto cfg = crossfader_.getConfig();
            cfg.faderStart = ! cfg.faderStart;
            crossfader_.setConfig(cfg);
            break;
        }
        case ControlId::FlipModeToggle:
            flipMode_.store(! flipMode_.load(std::memory_order_relaxed), std::memory_order_relaxed);
            triggerPflAudioCue(2, 880.0f);
            break;
        case ControlId::TopologyToggle:
            topology_ = (topology_ == DeckTopology::PortablismSplit)
                            ? DeckTopology::DualBattle
                            : DeckTopology::PortablismSplit;
            triggerPflAudioCue(topology_ == DeckTopology::DualBattle ? 2 : 1, 988.0f);
            break;
        case ControlId::MetronomeToggle:
            training_.setMetronomeEnabled(! training_.isMetronomeEnabled());
            break;
        case ControlId::RecordWavToggle:
            recordToggleRequested_.store(true, std::memory_order_release);
            break;
        case ControlId::BrowseDelta:
            browseDeltaPending_.fetch_add(evt.intValue, std::memory_order_relaxed);
            break;
        case ControlId::BrowsePush:
            browsePushRequested_.store(true, std::memory_order_release);
            break;
        case ControlId::LoadTrack:
            if (evt.intValue == 2)
            {
                const int otherIdx = 1 - dIdx;
                const auto otherSnap = decks_[static_cast<size_t>(otherIdx)].getUiSnapshot();
                d.jumpToNormalizedPosition(otherSnap.playheadNorm, true);
                d.setPlaying(otherSnap.playing, true);
            }
            else
            {
                loadDeckRequested_.store(dIdx, std::memory_order_release);
            }
            break;
        case ControlId::RandomSample:
            randomSampleRequested_.store(true, std::memory_order_release);
            break;
        case ControlId::SampleSlotSelect:
            loadDeckRequested_.store(evt.intValue, std::memory_order_release);
            break;
        default:
            break;
    }
}

void ScratchEngine::applyControlEvent(const ControlEvent& evt) noexcept
{
    if (evt.id == ControlId::None)
        return;

    const int dIdx = mapLogicalDeck(evt.deck);
    ScratchDeck& d = decks_[static_cast<size_t>(dIdx)];
    const bool pressed = (evt.flags & 0x01u) != 0;
    const bool shifted = (evt.flags & 0x02u) != 0;

    if (applyDeckMotionAndTransport(d, evt))
        return;
    if (applyDeckPadsAndStems(d, evt, pressed, shifted))
        return;
    if (applyMixerEvent(d, evt))
        return;
    applyModeAndLibraryEvent(d, dIdx, evt);
}

void ScratchEngine::mixPflSample(float d1L, float d1R, float d2L, float d2R,
                                 float mixL, float mixR, float auxMono,
                                 float prevL, float prevR,
                                 float& outL, float& outR) const noexcept
{
    float pL = auxMono + prevL;
    float pR = auxMono + prevR;
    const bool pfl0 = decks_[0].isPflEnabled();
    const bool pfl1 = decks_[1].isPflEnabled();
    if (pfl0)
    {
        pL += d1L;
        pR += d1R;
    }
    if (pfl1)
    {
        pL += d2L;
        pR += d2R;
    }
    if (! pfl0 && ! pfl1 && previewGain_ < 0.01f)
    {
        // Default to Master monitor + private click in headphones when neither PFL nor preview is engaged
        pL += mixL * 0.85f;
        pR += mixR * 0.85f;
    }
    outL = std::clamp(pL * smoothCueLevel_, -1.0f, 1.0f);
    outR = std::clamp(pR * smoothCueLevel_, -1.0f, 1.0f);
}

void ScratchEngine::renderBlock(float* mainOutL,
                                float* mainOutR,
                                int numSamples,
                                const ControlEvent* sortedEvents,
                                int numSortedEvents,
                                float* pflOutL,
                                float* pflOutR,
                                float* isoDeck1L,
                                float* isoDeck1R,
                                float* isoDeck2L,
                                float* isoDeck2R) noexcept
{
    if (mainOutL == nullptr || mainOutR == nullptr || numSamples <= 0)
        return;

    // Drain any lock-free hardware events (HID / Direct RawMIDI) queued prior to this block
    ControlEvent hwEvt {};
    while (hwQueue_.pop(hwEvt))
        applyControlEvent(hwEvt);

    int eventCursor = 0;

    for (int i = 0; i < numSamples; ++i)
    {
        // Apply all sample-accurate events stamped at sample `i`
        while (sortedEvents != nullptr && eventCursor < numSortedEvents
               && sortedEvents[eventCursor].sampleOffset <= i)
        {
            applyControlEvent(sortedEvents[eventCursor]);
            ++eventCursor;
        }

        // Crossfader Fade FX sweep tracks distance from open endpoints
        const float xfPos = crossfader_.getCalibratedPosition();
        const float fadeDepth = 1.0f - std::abs(2.0f * xfPos - 1.0f);
        if (decks_[0].fx().isFadeFxArmed())
        {
            decks_[0].fx().setFadeFxSweepAmount(fadeDepth);
            decks_[1].fx().setFadeFxSweepAmount(fadeDepth);
        }

        const auto xf = crossfader_.processSample();
        if (xf.faderStartTriggered)
            decks_[0].triggerFaderStart();

        float d1L = 0.0f;
        float d1R = 0.0f;
        float d2L = 0.0f;
        float d2R = 0.0f;

        decks_[0].processSample(d1L, d1R);
        decks_[1].processSample(d2L, d2R);

        const float cut1L = d1L * xf.gainDeck1;
        const float cut1R = d1R * xf.gainDeck1;
        const float cut2L = d2L * xf.gainDeck2;
        const float cut2R = d2R * xf.gainDeck2;

        if (isoDeck1L != nullptr && isoDeck1R != nullptr)
        {
            isoDeck1L[i] = cut1L;
            isoDeck1R[i] = cut1R;
        }
        if (isoDeck2L != nullptr && isoDeck2R != nullptr)
        {
            isoDeck2L[i] = cut2L;
            isoDeck2R[i] = cut2R;
        }

        const float targetMain = mainLevel_.load(std::memory_order_relaxed);
        smoothMainLevel_ += (targetMain - smoothMainLevel_) * 0.005f;
        const float targetCue = cueLevel_.load(std::memory_order_relaxed);
        smoothCueLevel_ += (targetCue - smoothCueLevel_) * 0.005f;
        const float mainBeep = processMainCueBeep();
        float prevL = 0.0f;
        float prevR = 0.0f;
        processPreviewSample(prevL, prevR);

        const bool hasSeparatePfl = (pflOutL != nullptr && pflOutR != nullptr);
        const float mainPrevL = hasSeparatePfl ? 0.0f : prevL;
        const float mainPrevR = hasSeparatePfl ? 0.0f : prevR;

        const float mixL = std::tanh((cut1L + cut2L) * smoothMainLevel_ + mainPrevL + mainBeep);
        const float mixR = std::tanh((cut1R + cut2R) * smoothMainLevel_ + mainPrevR + mainBeep);

        mainOutL[i] = mixL;
        mainOutR[i] = mixR;

        // Training metronome + telemetry (PFL headphone bus ONLY — never leaks to Main PA!)
        const float metroClick = training_.processSampleAndTelemetry(
            static_cast<float>(decks_[0].vinyl().getCurrentVelocity()),
            xf.gainDeck1);
        const float cueBeep = processAudioCueBeep();

        if (hasSeparatePfl)
        {
            mixPflSample(d1L, d1R, d2L, d2R, mixL, mixR, metroClick + cueBeep,
                         prevL, prevR, pflOutL[i], pflOutR[i]);
        }
    }

    // Apply any trailing events stamped past numSamples-1
    while (sortedEvents != nullptr && eventCursor < numSortedEvents)
    {
        applyControlEvent(sortedEvents[eventCursor]);
        ++eventCursor;
    }

    // Lock-free push to 24-bit WAV recorder when active
    if (recorder_.isRecording())
    {
        const float* ptrs[2] = { mainOutL, mainOutR };
        recorder_.pushAudioBlock(ptrs, 2, numSamples);
    }
}

ScratchEngine::LedState ScratchEngine::getLedState() const noexcept
{
    LedState leds {};
    const bool flipped = flipMode_.load(std::memory_order_relaxed);
    for (size_t i = 0; i < 2; ++i)
    {
        const size_t logical = flipped ? (1u - i) : i;
        const auto snap = decks_[logical].getUiSnapshot();
        leds.playLit[i] = snap.playing;
        leds.cueLit[i] = (logical == 1) ? recorder_.isRecording() : snap.touched;
        leds.syncLit[i] = (snap.pitchRangePercent >= 99.0);
        leds.pflLit[i] = snap.pflActive;
        leds.acapellaLit[i] = snap.acapella;
        leds.instrumentalLit[i] = snap.instrumental;
        leds.padBank[i] = snap.activePadBank;
        leds.activeLoopPad[i] = static_cast<int8_t>(snap.activeLoopPad);
        leds.sliceLoopPad[i] = static_cast<int8_t>(snap.sliceLoopPad);
        for (size_t p = 0; p < 4; ++p)
        {
            leds.cueSet[i][p] = (snap.hotCues[p] >= 0.0);
            leds.stemActive[i][p] = ! snap.stemMuted[p];
        }
    }
    leds.fadeFxArmed = decks_[0].fx().isFadeFxArmed();
    leds.recordingWav = recorder_.isRecording();
    return leds;
}

} // namespace miniscratch
