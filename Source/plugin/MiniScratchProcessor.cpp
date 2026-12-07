// SPDX-License-Identifier: GPL-3.0-or-later
#include "MiniScratchProcessor.h"

#if ! defined(MINISCRATCH_TESTING)
#include "MiniScratchEditor.h"
#endif

#include <algorithm>
#include <cmath>
#include <random>

namespace miniscratch
{

StandaloneAudioHost::DeviceManagerGetter StandaloneAudioHost::getDeviceManager = nullptr;
StandaloneAudioHost::SaveStateFn StandaloneAudioHost::saveDeviceState = nullptr;
StandaloneAudioHost::ConfigureSteamDeckFn StandaloneAudioHost::configureSteamDeckWindow = nullptr;

bool StandaloneAudioHost::isSteamDeckEnvironment() noexcept
{
#if defined(MINISCRATCH_STEAMDECK)
    return true;
#else
    return juce::SystemStats::getEnvironmentVariable("SteamDeck", {}).equalsIgnoreCase("1")
           || juce::SystemStats::getEnvironmentVariable("MINISCRATCH_STEAMDECK", {}).equalsIgnoreCase("1")
           || juce::SystemStats::getEnvironmentVariable("GAMESCOPE_WAYLAND_DISPLAY", {}).isNotEmpty();
#endif
}

double MiniScratchProcessor::pitchRangePercentForIndex(int idx) noexcept
{
    const auto clamped = static_cast<size_t>(std::clamp(idx, 0, static_cast<int>(kPitchRangePresets.size()) - 1));
    return kPitchRangePresets[clamped];
}

int MiniScratchProcessor::pitchRangeIndexForPercent(double pct) noexcept
{
    int bestIdx = kDefaultPitchRangeIndex;
    double bestDiff = 1e9;
    for (size_t i = 0; i < kPitchRangePresets.size(); ++i)
    {
        const double diff = std::abs(kPitchRangePresets[i] - pct);
        if (diff < bestDiff)
        {
            bestDiff = diff;
            bestIdx = static_cast<int>(i);
        }
    }
    return bestIdx;
}

int MiniScratchProcessor::pitchOctavesForIndex(int idx) noexcept
{
    return std::clamp(idx, 0, 5) + 1; // 0..5 -> 1..6 octaves
}

juce::AudioProcessorValueTreeState::ParameterLayout MiniScratchProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Shared / Main Battle Mixer parameters
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "crossfader", 1 }, "Crossfader", 0.0f, 1.0f, 0.5f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "cutInLag", 1 }, "Cut-In Lag",
        juce::NormalisableRange<float>(0.005f, 0.50f, 0.001f, 0.55f), 0.015f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "mainLevel", 1 }, "Main Level", 0.0f, 1.0f, 0.9f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "cueLevel", 1 }, "Cue Level", 0.0f, 1.0f, 0.85f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "hamster", 1 }, "Hamster Reverse", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "mixMode", 1 }, "Mix Mode", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "faderStart", 1 }, "Shinobi Fader Start", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "flipMode", 1 }, "Shinobi Flip Mode", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "fadeFxArmed", 1 }, "Fade FX Armed", false));

    // Independent Per-Deck Preset & Performance parameters (Deck 1 & Deck 2)
    const juce::String pm(juce::CharPointer_UTF8("\xc2\xb1"));
    const juce::StringArray pctChoices { pm + "6%", pm + "8%", pm + "10%", pm + "16%", pm + "25%", pm + "50%", pm + "100%" };
    const juce::StringArray octChoices { pm + "1 Oct", pm + "2 Oct", pm + "3 Oct", pm + "4 Oct", pm + "5 Oct", pm + "6 Oct" };
    juce::StringArray scaleNames;
    for (const char* name : PitchQuantizer::kScaleNames)
        scaleNames.add(name);

    for (int d = 1; d <= 2; ++d)
    {
        const juce::String pfx = "deck" + juce::String(d);
        const juce::String lbl = "Deck " + juce::String(d) + " ";

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pfx + "Level", 1 }, lbl + "Level", 0.0f, 1.0f, d == 1 ? 0.9f : 0.85f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pfx + "Filter", 1 }, lbl + "Filter/Low", -1.0f, 1.0f, 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pfx + "Pitch", 1 }, lbl + "Pitch", -1.0f, 1.0f, 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { pfx + "PitchMode", 1 }, lbl + "Pitch Mode",
            juce::StringArray { "%", "OCT" }, 0));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { pfx + "PitchRange", 1 }, lbl + "Pitch Range",
            pctChoices, kDefaultPitchRangeIndex));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { pfx + "PitchOctaveRange", 1 }, lbl + "Pitch Octave Range",
            octChoices, kDefaultPitchOctaveIndex));
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { pfx + "PitchSnap", 1 }, lbl + "Pitch Snap", false));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { pfx + "PitchScale", 1 }, lbl + "Pitch Scale", scaleNames, 0));
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { pfx + "PitchInvert", 1 }, lbl + "Swap Pitch Polarity", false));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pfx + "Slipmat", 1 }, lbl + "Slipmat Tightness", 0.0f, 1.0f, 0.85f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pfx + "BrakeTime", 1 }, lbl + "Stop / Tape Brake",
            juce::NormalisableRange<float>(0.02f, 4.0f, 0.01f, 0.5f), 0.28f));
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { pfx + "JogReverse", 1 }, lbl + "Jog Reverse", false));
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { pfx + "LowEq", 1 }, lbl + "Low EQ Mode", false));
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { pfx + "LoopTrack", 1 }, lbl + "Loop Track", true));
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { pfx + "Xfader", 1 }, lbl + "Crossfader Route", d == 1));
    }

    return { params.begin(), params.end() };
}

MiniScratchProcessor::MiniScratchProcessor()
    : AudioProcessor(BusesProperties()
                         .withOutput("Main Out", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Headphone PFL", juce::AudioChannelSet::stereo(), false)
                         .withOutput("Deck 1 Iso", juce::AudioChannelSet::stereo(), false)
                         .withOutput("Deck 2 Iso", juce::AudioChannelSet::stereo(), false)),
      apvts_(*this, nullptr, "MINISCRATCH_STATE", createParameterLayout()),
      directMidi_(hwMap_, engine_.hardwareEventQueue()),
      hidTransport_(engine_.hardwareEventQueue())
{
    pCrossfader_ = apvts_.getRawParameterValue("crossfader");
    pCutInLag_ = apvts_.getRawParameterValue("cutInLag");
    pMainLevel_ = apvts_.getRawParameterValue("mainLevel");
    pCueLevel_ = apvts_.getRawParameterValue("cueLevel");
    pHamster_ = apvts_.getRawParameterValue("hamster");
    pMixMode_ = apvts_.getRawParameterValue("mixMode");
    pFaderStart_ = apvts_.getRawParameterValue("faderStart");
    pFlipMode_ = apvts_.getRawParameterValue("flipMode");
    pFadeFxArmed_ = apvts_.getRawParameterValue("fadeFxArmed");

    for (size_t i = 0; i < 2; ++i)
    {
        const juce::String pfx = (i == 0) ? "deck1" : "deck2";
        auto& dp = deckParams_[i];
        dp.pLevel = apvts_.getRawParameterValue(pfx + "Level");
        dp.pFilter = apvts_.getRawParameterValue(pfx + "Filter");
        dp.pPitch = apvts_.getRawParameterValue(pfx + "Pitch");
        dp.pPitchMode = apvts_.getRawParameterValue(pfx + "PitchMode");
        dp.pPitchRange = apvts_.getRawParameterValue(pfx + "PitchRange");
        dp.pPitchOctaveRange = apvts_.getRawParameterValue(pfx + "PitchOctaveRange");
        dp.pPitchSnap = apvts_.getRawParameterValue(pfx + "PitchSnap");
        dp.pPitchScale = apvts_.getRawParameterValue(pfx + "PitchScale");
        dp.pPitchInvert = apvts_.getRawParameterValue(pfx + "PitchInvert");
        dp.pSlipmat = apvts_.getRawParameterValue(pfx + "Slipmat");
        dp.pBrakeTime = apvts_.getRawParameterValue(pfx + "BrakeTime");
        dp.pJogReverse = apvts_.getRawParameterValue(pfx + "JogReverse");
        dp.pLowEq = apvts_.getRawParameterValue(pfx + "LowEq");
        dp.pLoopTrack = apvts_.getRawParameterValue(pfx + "LoopTrack");
        dp.pXfader = apvts_.getRawParameterValue(pfx + "Xfader");
        dp.lastLevel.store(i == 0 ? 0.9f : 0.85f, std::memory_order_relaxed);
        dp.lastXfader.store(i == 0, std::memory_order_relaxed);
    }

    // Load optional Phase 0 hardware profile override if present in user data dir
    const auto userMapFile = ConfigStore::getDefaultUserDataDir().getChildFile("mixtrack_go_map.json");
    if (userMapFile.existsAsFile())
        hwMap_.loadProfileJson(userMapFile);

    midiCodec_.setIntervalsPerRev(hwMap_.getProfile().intervalsPerRev);
    engine_.prepare(48000.0, 512);
    engine_.loadDefaultStarterSamples();

#if defined(MINISCRATCH_TESTING)
    crate_ = CrateStore::createDefaultStarterCrate();
#else
    // Reopen the last opened/saved Virtual Crate automatically (facilitates headless & Standalone rigs!)
    const auto lastCrate = ConfigStore::getLastCrateFile();
    if (lastCrate.existsAsFile())
    {
        crateFile_ = lastCrate;
        crate_ = CrateStore::loadFromFile(crateFile_);
    }
    else
    {
        crateFile_ = ConfigStore::getDefaultUserDataDir().getChildFile(CrateStore::kDefaultCrateFileName);
        if (crateFile_.existsAsFile())
        {
            crate_ = CrateStore::loadFromFile(crateFile_);
        }
        else
        {
            crate_ = CrateStore::createDefaultStarterCrate();
            (void) CrateStore::saveToFile(crateFile_, crate_);
        }
        rememberLastCrateFile(crateFile_);
    }

    if (! crate_.presets.empty())
    {
        const int maxIdx = static_cast<int>(crate_.presets.size()) - 1;
        const int d0Idx = std::clamp(crate_.activeDeckPresets[0], 0, maxIdx);
        (void) loadPresetToDeck(0, d0Idx);
        if (crate_.presets.size() > 1)
        {
            const int d1Idx = std::clamp(crate_.activeDeckPresets[1], 0, maxIdx);
            (void) loadPresetToDeck(1, d1Idx);
        }
    }

    if (crate_.hasSharedConfig)
        CrateStore::applySharedConfig(engine_, crate_.sharedConfig);

    // Sync reopened crate's shared mixer config + Deck 1/2 preset settings into APVTS before audio starts
    syncEngineToParameters();
    loadStandaloneAudioRouting();

    // Default to Direct/HID mode in Standalone, MIDI DAW-Record mode inside VST3/AU hosts!
    if (wrapperType == wrapperType_Standalone)
        setInputMode(InputMode::HidDirect);
    else
        setInputMode(InputMode::MidiDawRecord);

    startTimerHz(30); // Non-RT LED feedback, Virtual Crate navigation & recording requests
#endif
}

MiniScratchProcessor::~MiniScratchProcessor()
{
    stopTimer();
    directMidi_.close();
    hidTransport_.close();
}

void MiniScratchProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate_ = std::max(8000.0, sampleRate);
    engine_.prepare(currentSampleRate_, samplesPerBlock);
    midiCodec_.reset();
    syncParametersToEngine();
}

void MiniScratchProcessor::releaseResources()
{
}

bool MiniScratchProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();

    // In Standalone mode, JUCE disables auxiliary buses and routes all active hardware channels
    // onto Bus 0 so we accept 2..16 channels (e.g. MixTrack Go 4-ch: Ch 1-2 Main, Ch 3-4 Cue/PFL!).
    if (wrapperType == wrapperType_Standalone)
        return mainOut.size() >= 2 && mainOut.size() <= 16;

    // In DAW plugin formats (VST3/AU/AUv3), Main is stereo and aux buses are disabled or stereo
    if (mainOut != juce::AudioChannelSet::stereo())
        return false;

    for (int bus = 1; bus < layouts.outputBuses.size(); ++bus)
    {
        const auto ch = layouts.outputBuses.getReference(bus);
        if (! ch.isDisabled() && ch != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void MiniScratchProcessor::syncParametersToEngine() noexcept
{
    if (mirroringToHost_.load(std::memory_order_acquire))
        return;

    auto syncFloat = [&](std::atomic<float>* rawParam, std::atomic<float>& lastVal, auto&& applyFn) noexcept {
        const float cur = rawParam->load(std::memory_order_relaxed);
        if (std::abs(cur - lastVal.load(std::memory_order_relaxed)) > 1e-4f)
        {
            lastVal.store(cur, std::memory_order_relaxed);
            applyFn(cur);
        }
    };

    auto syncBool = [&](std::atomic<float>* rawParam, std::atomic<bool>& lastVal, auto&& applyFn) noexcept {
        const bool cur = rawParam->load(std::memory_order_relaxed) >= 0.5f;
        if (cur != lastVal.load(std::memory_order_relaxed))
        {
            lastVal.store(cur, std::memory_order_relaxed);
            applyFn(cur);
        }
    };

    auto syncChoice = [&](std::atomic<float>* rawParam, std::atomic<int>& lastVal, auto&& applyFn) noexcept {
        const int cur = static_cast<int>(std::lround(rawParam->load(std::memory_order_relaxed)));
        if (cur != lastVal.load(std::memory_order_relaxed))
        {
            lastVal.store(cur, std::memory_order_relaxed);
            applyFn(cur);
        }
    };

    // --- Shared / Main Battle Mixer ---
    auto xfCfg = engine_.crossfader().getConfig();
    bool xfCfgDirty = false;
    syncFloat(pCutInLag_, lastParamCutInLag_, [&](float v) noexcept { xfCfg.cutInLag = v; xfCfgDirty = true; });
    syncBool(pHamster_, lastParamHamster_, [&](bool v) noexcept { xfCfg.hamster = v; xfCfgDirty = true; });
    syncBool(pMixMode_, lastParamMixMode_, [&](bool v) noexcept { xfCfg.mixMode = v; xfCfgDirty = true; });
    syncBool(pFaderStart_, lastParamFaderStart_, [&](bool v) noexcept { xfCfg.faderStart = v; xfCfgDirty = true; });
    syncBool(deckParams_[0].pXfader, deckParams_[0].lastXfader,
             [&](bool v) noexcept { xfCfg.deck1UseCrossfader = v; xfCfgDirty = true; });
    syncBool(deckParams_[1].pXfader, deckParams_[1].lastXfader,
             [&](bool v) noexcept { xfCfg.cutBeat = v; xfCfgDirty = true; });
    if (xfCfgDirty)
        engine_.crossfader().setConfig(xfCfg);

    syncFloat(pCrossfader_, lastParamXfader_, [&](float v) noexcept { engine_.crossfader().setRawPosition(v); });
    syncFloat(pMainLevel_, lastParamMainLevel_, [&](float v) noexcept { engine_.setMainLevel(v); });
    syncFloat(pCueLevel_, lastParamCueLevel_, [&](float v) noexcept { engine_.setCueLevel(v); });
    syncBool(pFlipMode_, lastParamFlipMode_, [&](bool v) noexcept { engine_.setFlipMode(v); });
    syncBool(pFadeFxArmed_, lastParamFadeFxArmed_, [&](bool v) noexcept {
        engine_.deck(0).fx().setFadeFxArmed(v);
        engine_.deck(1).fx().setFadeFxArmed(v);
    });

    // --- Independent Per-Deck Parameters (Deck 1 & Deck 2) ---
    for (int d = 0; d < 2; ++d)
    {
        auto& dp = deckParams_[static_cast<size_t>(d)];
        auto& deck = engine_.deck(d);

        syncFloat(dp.pLevel, dp.lastLevel, [&](float v) noexcept { deck.setChannelLevel(v); });
        syncFloat(dp.pFilter, dp.lastFilter, [&](float v) noexcept { deck.fx().setFilterKnob(v); });
        syncFloat(dp.pPitch, dp.lastPitch, [&](float v) noexcept { deck.setPitchNormalized(v); });
        syncChoice(dp.pPitchMode, dp.lastPitchModeIdx, [&](int idx) noexcept {
            deck.setPitchMode(idx == 1 ? PitchMode::Octave : PitchMode::Percent);
        });
        syncChoice(dp.pPitchRange, dp.lastPitchRangeIdx, [&](int idx) noexcept {
            deck.setPitchRangePercent(pitchRangePercentForIndex(idx));
        });
        syncChoice(dp.pPitchOctaveRange, dp.lastPitchOctaveIdx, [&](int idx) noexcept {
            deck.setPitchOctaveRange(pitchOctavesForIndex(idx));
        });
        syncBool(dp.pPitchSnap, dp.lastPitchSnap, [&](bool v) noexcept { deck.setPitchSnapEnabled(v); });
        syncChoice(dp.pPitchScale, dp.lastPitchScaleIdx, [&](int idx) noexcept {
            deck.setPitchScale(static_cast<PitchScale>(std::clamp(idx, 0, PitchQuantizer::kNumScales - 1)));
        });
        syncBool(dp.pPitchInvert, dp.lastPitchInvert, [&](bool v) noexcept { deck.setPitchPolarityInverted(v); });

        auto vc = deck.vinyl().getConfig();
        bool vcDirty = false;
        syncFloat(dp.pSlipmat, dp.lastSlipmat, [&](float v) noexcept {
            vc.slipmatTightness = static_cast<double>(v);
            vcDirty = true;
        });
        syncFloat(dp.pBrakeTime, dp.lastBrakeTime, [&](float v) noexcept {
            vc.brakeTimeSec = static_cast<double>(v);
            vcDirty = true;
        });
        syncBool(dp.pJogReverse, dp.lastJogReverse, [&](bool v) noexcept {
            vc.jogReverse = v;
            vcDirty = true;
        });
        if (vcDirty)
            deck.vinyl().setConfig(vc);

        syncBool(dp.pLowEq, dp.lastLowEq, [&](bool v) noexcept { deck.fx().setLowEqMode(v); });
        syncBool(dp.pLoopTrack, dp.lastLoopTrack, [&](bool v) noexcept { deck.setLoopWholeTrack(v); });
    }
}

void MiniScratchProcessor::syncEngineToParameters()
{
    // Reflect live hardware knob / pitch fader / crossfader / crate preset state back into APVTS
    // (runs on the 30 Hz message thread — race-free via mirroringToHost_ guard, drives UI & DAW automation!)
    auto mirrorFloat = [&](const juce::String& paramId, std::atomic<float>* rawParam,
                           std::atomic<float>& lastVal, float engineVal, float tol = 0.002f) {
        if (auto* param = apvts_.getParameter(paramId))
        {
            const float current = rawParam->load(std::memory_order_relaxed);
            if (std::abs(engineVal - current) > tol)
            {
                mirroringToHost_.store(true, std::memory_order_release);
                param->setValueNotifyingHost(param->convertTo0to1(engineVal));
                lastVal.store(rawParam->load(std::memory_order_relaxed), std::memory_order_release);
                mirroringToHost_.store(false, std::memory_order_release);
            }
        }
    };

    auto mirrorBool = [&](const juce::String& paramId, std::atomic<float>* rawParam,
                          std::atomic<bool>& lastVal, bool engineVal) {
        if (auto* param = apvts_.getParameter(paramId))
        {
            const bool current = rawParam->load(std::memory_order_relaxed) >= 0.5f;
            if (engineVal != current)
            {
                mirroringToHost_.store(true, std::memory_order_release);
                param->setValueNotifyingHost(engineVal ? 1.0f : 0.0f);
                lastVal.store(rawParam->load(std::memory_order_relaxed) >= 0.5f, std::memory_order_release);
                mirroringToHost_.store(false, std::memory_order_release);
            }
        }
    };

    auto mirrorChoice = [&](const juce::String& paramId, std::atomic<float>* rawParam,
                            std::atomic<int>& lastVal, int engineIdx) {
        if (auto* param = apvts_.getParameter(paramId))
        {
            const int curIdx = static_cast<int>(std::lround(rawParam->load(std::memory_order_relaxed)));
            if (engineIdx != curIdx)
            {
                mirroringToHost_.store(true, std::memory_order_release);
                param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(engineIdx)));
                lastVal.store(static_cast<int>(std::lround(rawParam->load(std::memory_order_relaxed))),
                              std::memory_order_release);
                mirroringToHost_.store(false, std::memory_order_release);
            }
        }
    };

    // Shared / Main Mixer mirrors
    const auto xfCfg = engine_.crossfader().getConfig();
    mirrorFloat("crossfader", pCrossfader_, lastParamXfader_, engine_.crossfader().getRawPosition());
    mirrorFloat("cutInLag", pCutInLag_, lastParamCutInLag_, xfCfg.cutInLag, 0.0005f);
    mirrorFloat("mainLevel", pMainLevel_, lastParamMainLevel_, engine_.getMainLevel());
    mirrorFloat("cueLevel", pCueLevel_, lastParamCueLevel_, engine_.getCueLevel());
    mirrorBool("hamster", pHamster_, lastParamHamster_, xfCfg.hamster);
    mirrorBool("mixMode", pMixMode_, lastParamMixMode_, xfCfg.mixMode);
    mirrorBool("faderStart", pFaderStart_, lastParamFaderStart_, xfCfg.faderStart);
    mirrorBool("flipMode", pFlipMode_, lastParamFlipMode_, engine_.isFlipMode());
    mirrorBool("fadeFxArmed", pFadeFxArmed_, lastParamFadeFxArmed_, engine_.deck(0).fx().isFadeFxArmed());

    // Independent Per-Deck mirrors
    for (int d = 0; d < 2; ++d)
    {
        const juce::String pfx = (d == 0) ? "deck1" : "deck2";
        auto& dp = deckParams_[static_cast<size_t>(d)];
        const auto snap = engine_.deck(d).getUiSnapshot();
        const auto vc = engine_.deck(d).vinyl().getConfig();

        mirrorFloat(pfx + "Level", dp.pLevel, dp.lastLevel, snap.channelLevel);
        mirrorFloat(pfx + "Filter", dp.pFilter, dp.lastFilter, snap.filterKnob);
        mirrorFloat(pfx + "Pitch", dp.pPitch, dp.lastPitch, static_cast<float>(snap.pitchNormalized));
        mirrorChoice(pfx + "PitchMode", dp.pPitchMode, dp.lastPitchModeIdx, static_cast<int>(snap.pitchMode));
        mirrorChoice(pfx + "PitchRange", dp.pPitchRange, dp.lastPitchRangeIdx,
                     pitchRangeIndexForPercent(snap.pitchRangePercent));
        mirrorChoice(pfx + "PitchOctaveRange", dp.pPitchOctaveRange, dp.lastPitchOctaveIdx,
                     std::clamp(snap.pitchOctaveRange - 1, 0, 5));
        mirrorBool(pfx + "PitchSnap", dp.pPitchSnap, dp.lastPitchSnap, snap.pitchSnapEnabled);
        mirrorChoice(pfx + "PitchScale", dp.pPitchScale, dp.lastPitchScaleIdx, static_cast<int>(snap.pitchScale));
        mirrorBool(pfx + "PitchInvert", dp.pPitchInvert, dp.lastPitchInvert, snap.pitchPolarityInverted);
        mirrorFloat(pfx + "Slipmat", dp.pSlipmat, dp.lastSlipmat, static_cast<float>(vc.slipmatTightness));
        mirrorFloat(pfx + "BrakeTime", dp.pBrakeTime, dp.lastBrakeTime, static_cast<float>(vc.brakeTimeSec), 0.005f);
        mirrorBool(pfx + "JogReverse", dp.pJogReverse, dp.lastJogReverse, vc.jogReverse);
        mirrorBool(pfx + "LowEq", dp.pLowEq, dp.lastLowEq, snap.lowEqMode);
        mirrorBool(pfx + "LoopTrack", dp.pLoopTrack, dp.lastLoopTrack, snap.loopWholeTrack);
        mirrorBool(pfx + "Xfader", dp.pXfader, dp.lastXfader,
                   d == 0 ? xfCfg.deck1UseCrossfader : xfCfg.cutBeat);
    }
}

int MiniScratchProcessor::decodeAndRelayMidi(juce::MidiBuffer& midiMessages) noexcept
{
    int numEvents = 0;
    if (getInputMode() == InputMode::MidiDawRecord)
    {
        for (const auto metadata : midiMessages)
        {
            if (static_cast<size_t>(numEvents) >= kMaxBlockEvents)
                break;

            ControlEvent evt {};
            if (midiCodec_.decodeIncomingMidi(metadata.getMessage(),
                                              metadata.samplePosition,
                                              hwMap_,
                                              true,
                                              evt))
            {
                blockEvents_[static_cast<size_t>(numEvents++)] = evt;
            }
        }
    }

    // Clear incoming MIDI buffer and optionally re-emit Canonical Ch-1 MIDI out for DAW capture
    midiMessages.clear();
    if (canonicalMidiOut_.load(std::memory_order_relaxed) && numEvents > 0)
    {
        for (int i = 0; i < numEvents; ++i)
            midiCodec_.encodeEvent(blockEvents_[static_cast<size_t>(i)],
                                   midiMessages,
                                   blockEvents_[static_cast<size_t>(i)].sampleOffset);
    }
    return numEvents;
}

MiniScratchProcessor::BlockOutputPointers MiniScratchProcessor::resolveOutputPointers(
    juce::AudioBuffer<float>& buffer) noexcept
{
    BlockOutputPointers out {};
    if (wrapperType == wrapperType_Standalone)
    {
        const int totalCh = buffer.getNumChannels();
        if (totalCh >= 2)
        {
            const int numPairs = totalCh / 2;
            const int mainPair = std::clamp(standaloneMainOutPair_.load(std::memory_order_relaxed), 0, numPairs - 1);
            out.mainL = buffer.getWritePointer(mainPair * 2);
            out.mainR = buffer.getWritePointer(mainPair * 2 + 1);

            const int cuePair = standaloneCueOutPair_.load(std::memory_order_relaxed);
            if (cuePair >= 0 && cuePair < numPairs && cuePair != mainPair)
            {
                out.pflL = buffer.getWritePointer(cuePair * 2);
                out.pflR = buffer.getWritePointer(cuePair * 2 + 1);
            }
        }
        else if (totalCh == 1)
        {
            out.mainL = buffer.getWritePointer(0);
            out.mainR = out.mainL;
        }
        return out;
    }

    auto mainBus = getBusBuffer(buffer, false, 0);
    out.mainL = mainBus.getNumChannels() > 0 ? mainBus.getWritePointer(0) : nullptr;
    out.mainR = mainBus.getNumChannels() > 1 ? mainBus.getWritePointer(1) : out.mainL;

    auto assignAuxStereo = [&](int busIdx, float*& dstL, float*& dstR) noexcept {
        if (getBusCount(false) > busIdx && getBus(false, busIdx)->isEnabled())
        {
            auto b = getBusBuffer(buffer, false, busIdx);
            if (b.getNumChannels() >= 2)
            {
                dstL = b.getWritePointer(0);
                dstR = b.getWritePointer(1);
            }
        }
    };
    assignAuxStereo(1, out.pflL, out.pflR);
    assignAuxStereo(2, out.iso1L, out.iso1R);
    assignAuxStereo(3, out.iso2L, out.iso2R);
    return out;
}

void MiniScratchProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                        juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.clear(ch, 0, numSamples);

    if (auto* playHead = getPlayHead())
    {
        if (const auto pos = playHead->getPosition())
        {
            if (const auto bpm = pos->getBpm())
                engine_.setHostBpm(*bpm);
        }
    }

    syncParametersToEngine();
    const int numEvents = decodeAndRelayMidi(midiMessages);
    const auto out = resolveOutputPointers(buffer);

    engine_.renderBlock(out.mainL,
                        out.mainR,
                        numSamples,
                        numEvents > 0 ? blockEvents_.data() : nullptr,
                        numEvents,
                        out.pflL,
                        out.pflR,
                        out.iso1L,
                        out.iso1R,
                        out.iso2L,
                        out.iso2R);
}

juce::AudioProcessorEditor* MiniScratchProcessor::createEditor()
{
#if defined(MINISCRATCH_TESTING)
    return nullptr;
#else
    return new MiniScratchEditor(*this);
#endif
}

void MiniScratchProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts_.copyState();
    state.setProperty("inputMode", static_cast<int>(getInputMode()), nullptr);
    state.setProperty("calMin", static_cast<double>(engine_.crossfader().getConfig().calMin), nullptr);
    state.setProperty("calMax", static_cast<double>(engine_.crossfader().getConfig().calMax), nullptr);
    state.setProperty("deck0File", loadedFiles_[0].getFullPathName(), nullptr);
    state.setProperty("deck1File", loadedFiles_[1].getFullPathName(), nullptr);
    {
        std::scoped_lock lock(crateMutex_);
        state.setProperty("crateFile", crateFile_.getFullPathName(), nullptr);
        state.setProperty("crateJson", CrateStore::toJsonString(crate_), nullptr);
    }
    state.setProperty("standaloneMainPair", standaloneMainOutPair_.load(std::memory_order_relaxed), nullptr);
    state.setProperty("standaloneCuePair", standaloneCueOutPair_.load(std::memory_order_relaxed), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void MiniScratchProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml(*xml);
        if (tree.isValid())
        {
            apvts_.replaceState(tree);
            if (tree.hasProperty("inputMode"))
                setInputMode(static_cast<InputMode>(static_cast<int>(tree.getProperty("inputMode"))));

            auto xfCfg = engine_.crossfader().getConfig();
            if (tree.hasProperty("calMin"))
                xfCfg.calMin = static_cast<float>(static_cast<double>(tree.getProperty("calMin")));
            if (tree.hasProperty("calMax"))
                xfCfg.calMax = static_cast<float>(static_cast<double>(tree.getProperty("calMax")));
            engine_.crossfader().setConfig(xfCfg);

            if (tree.hasProperty("standaloneMainPair") && tree.hasProperty("standaloneCuePair"))
            {
                setStandaloneOutputRouting(static_cast<int>(tree.getProperty("standaloneMainPair")),
                                           static_cast<int>(tree.getProperty("standaloneCuePair")),
                                           false);
            }

            if (tree.hasProperty("crateJson"))
            {
                const auto savedCrate = CrateStore::fromJsonString(tree.getProperty("crateJson").toString());
                const juce::File f(tree.getProperty("crateFile").toString());
                setCrateProject(savedCrate, f, false, false);
            }
            else if (tree.hasProperty("crateFile"))
            {
                const juce::File f(tree.getProperty("crateFile").toString());
                if (f.existsAsFile())
                    (void) openCrateFile(f);
            }

            for (int d = 0; d < 2; ++d)
            {
                const juce::String key = (d == 0) ? "deck0File" : "deck1File";
                const juce::String path = tree.getProperty(key).toString();
                if (path.isNotEmpty())
                    (void) loadAudioFileToDeck(d, juce::File(path));
            }
        }
    }
}

void MiniScratchProcessor::setInputMode(InputMode mode)
{
    inputMode_.store(static_cast<uint8_t>(mode), std::memory_order_release);
    reconnectHardware();
}

void MiniScratchProcessor::reconnectHardware()
{
#if defined(MINISCRATCH_TESTING)
    return;
#endif
    const auto mode = getInputMode();
    const bool isStandalone = (wrapperType == wrapperType_Standalone);

    if (mode == InputMode::HidDirect)
    {
        // Exclusive direct hardware mode: open HID (if available) + direct OS USB/BLE MIDI input & LEDs
        directMidi_.setRawMidiForwardCallback({});
        (void) hidTransport_.openFirstSupportedPortablismHid();
        (void) directMidi_.openAuto(hwMap_.getProfile().deviceNameMatch, true, true);
    }
    else if (isStandalone)
    {
        // Standalone MIDI Mode: still auto-open MixTrack Go so both modes work out of the box,
        // routing every hardware message through the Canonical Ch-1 Scratch-MIDI encode->decode path!
        hidTransport_.close();
        standaloneMidiLoopbackCodec_.setIntervalsPerRev(hwMap_.getProfile().intervalsPerRev);
        directMidi_.setRawMidiForwardCallback([this](const juce::MidiMessage& rawMsg) {
            ControlEvent hwEvt {};
            if (! hwMap_.translateHardwareMidi(rawMsg, 0, hwEvt))
                return;

            juce::MidiBuffer encoded;
            standaloneMidiLoopbackCodec_.encodeEvent(hwEvt, encoded, 0);
            if (encoded.isEmpty())
            {
                // Controls without a Canonical DAW lane (e.g., Browse/PadMode/Shift toggles) apply directly
                (void) engine_.hardwareEventQueue().push(hwEvt);
                return;
            }
            for (const auto meta : encoded)
            {
                ControlEvent decoded {};
                if (standaloneMidiLoopbackCodec_.decodeIncomingMidi(
                        meta.getMessage(), 0, standaloneLoopbackFallbackMap_, true, decoded))
                {
                    (void) engine_.hardwareEventQueue().push(decoded);
                }
            }
        });
        (void) directMidi_.openAuto(hwMap_.getProfile().deviceNameMatch, true, true);
    }
    else
    {
        // DAW VST3/AU MIDI Mode: release direct MIDI input so DAW owns it, keep LED output & exit-demo hot-plug!
        hidTransport_.close();
        directMidi_.setRawMidiForwardCallback({});
        (void) directMidi_.openAuto(hwMap_.getProfile().deviceNameMatch, false, true);
    }
}

void MiniScratchProcessor::pushUiControlEvent(const ControlEvent& evt) noexcept
{
    (void) engine_.hardwareEventQueue().push(evt);
}

bool MiniScratchProcessor::loadAudioFileToDeck(int deckIndex, const juce::File& fileOrDir)
{
    if (deckIndex < 0 || deckIndex > 1)
        return false;

    auto loaded = sampleCache_.loadFromFile(fileOrDir);
    if (loaded == nullptr)
        return false;

    loadedFiles_[static_cast<size_t>(deckIndex)] = fileOrDir;
    engine_.deck(deckIndex).setSample(loaded);
    return true;
}

void MiniScratchProcessor::toggleSessionRecording()
{
    if (engine_.recorder().isRecording())
    {
        engine_.recorder().stopRecording();
        engine_.triggerPflAudioCue(2, 660.0f);
    }
    else
    {
        const auto recDir = ConfigStore::getDefaultUserDataDir().getChildFile("Recordings");
        if (engine_.recorder().startRecording(recDir, currentSampleRate_, 2))
            engine_.triggerPflAudioCue(1, 1320.0f);
    }
}

void MiniScratchProcessor::calibrateCrossfaderLeft()
{
    engine_.crossfader().calibrateLeftEndpoint();
}

void MiniScratchProcessor::calibrateCrossfaderRight()
{
    engine_.crossfader().calibrateRightEndpoint();
}

// ==============================================================================
// Virtual Crate & Per-Deck Preset Management
// ==============================================================================
CrateProject MiniScratchProcessor::getCrateSnapshot() const
{
    std::scoped_lock lock(crateMutex_);
    return crate_;
}

juce::File MiniScratchProcessor::getCrateFile() const
{
    std::scoped_lock lock(crateMutex_);
    return crateFile_;
}

int MiniScratchProcessor::getSelectedCrateIndex() const
{
    std::scoped_lock lock(crateMutex_);
    return crate_.selectedIndex;
}

std::array<juce::String, 4> MiniScratchProcessor::getDeckPadLabels(int deckIndex) const
{
    std::scoped_lock lock(crateMutex_);
    return deckPadLabels_[deckIndex == 0 ? 0u : 1u];
}

SharedConsoleConfig MiniScratchProcessor::captureLiveSharedConfig() noexcept
{
    syncParametersToEngine();
    return CrateStore::captureSharedConfig(engine_);
}

void MiniScratchProcessor::rememberLastCrateFile(const juce::File& file) const
{
#if defined(MINISCRATCH_TESTING)
    juce::ignoreUnused(file);
#else
    if (file != juce::File {})
        (void) ConfigStore::saveLastCrateFile(file);
#endif
}

void MiniScratchProcessor::setCrateProject(CrateProject project,
                                           const juce::File& file,
                                           bool saveNow,
                                           bool applySharedConfig)
{
    stopCratePreview();
    bool shouldApplyShared = false;
    SharedConsoleConfig sharedToApply {};
    juce::File rememberedFile {};
    {
        std::scoped_lock lock(crateMutex_);
        if (project.presets.empty())
            project = CrateStore::createDefaultStarterCrate();
        const int maxIdx = static_cast<int>(project.presets.size()) - 1;
        project.selectedIndex = std::clamp(project.selectedIndex, 0, maxIdx);
        project.activeDeckPresets[0] = std::clamp(project.activeDeckPresets[0], 0, maxIdx);
        project.activeDeckPresets[1] = std::clamp(project.activeDeckPresets[1], 0, maxIdx);
        crate_ = std::move(project);
        activeDeckPresets_ = crate_.activeDeckPresets;
        if (file != juce::File {})
            crateFile_ = file;

        if (saveNow)
        {
            crate_.sharedConfig = captureLiveSharedConfig();
            crate_.hasSharedConfig = true;
            crate_.activeDeckPresets = activeDeckPresets_;
            if (crateFile_ != juce::File {})
            {
                (void) CrateStore::saveToFile(crateFile_, crate_);
                rememberedFile = crateFile_;
            }
        }
        else if (applySharedConfig && crate_.hasSharedConfig)
        {
            shouldApplyShared = true;
            sharedToApply = crate_.sharedConfig;
        }

        if (! saveNow && applySharedConfig && file != juce::File {})
            rememberedFile = file;
    }

    if (shouldApplyShared)
    {
        CrateStore::applySharedConfig(engine_, sharedToApply);
        syncEngineToParameters();
    }
    if (rememberedFile != juce::File {})
        rememberLastCrateFile(rememberedFile);

    crateRevision_.fetch_add(1u, std::memory_order_release);
}

bool MiniScratchProcessor::openCrateFile(const juce::File& file)
{
    if (! file.existsAsFile())
        return false;
    auto loaded = CrateStore::loadFromFile(file);
    const auto deckPresets = loaded.activeDeckPresets;
    const size_t numPresets = loaded.presets.size();
    const bool hasShared = loaded.hasSharedConfig;
    const auto shared = loaded.sharedConfig;
    setCrateProject(std::move(loaded), file, false, false);
    if (numPresets > 0)
        (void) loadPresetToDeck(0, std::clamp(deckPresets[0], 0, static_cast<int>(numPresets) - 1));
    if (numPresets > 1)
        (void) loadPresetToDeck(1, std::clamp(deckPresets[1], 0, static_cast<int>(numPresets) - 1));
    if (hasShared)
        CrateStore::applySharedConfig(engine_, shared);
    rememberLastCrateFile(file);
    syncEngineToParameters();
    directMidi_.requestFullLedResync();
    return true;
}

bool MiniScratchProcessor::saveCrateFile(const juce::File& file)
{
    const auto shared = captureLiveSharedConfig();
    juce::File savedTarget {};
    bool ok = false;
    {
        std::scoped_lock lock(crateMutex_);
        const auto target = (file != juce::File {}) ? file : crateFile_;
        if (target == juce::File {})
            return false;
        crateFile_ = target;
        crate_.sharedConfig = shared;
        crate_.hasSharedConfig = true;
        crate_.activeDeckPresets = activeDeckPresets_;
        ok = CrateStore::saveToFile(target, crate_);
        if (ok)
            savedTarget = target;
    }
    if (ok)
    {
        rememberLastCrateFile(savedTarget);
        crateRevision_.fetch_add(1u, std::memory_order_release);
    }
    return ok;
}

void MiniScratchProcessor::scrollCrateSelection(int delta)
{
    if (delta == 0)
        return;

    bool changed = false;
    {
        std::scoped_lock lock(crateMutex_);
        if (crate_.presets.empty())
            return;
        const int n = static_cast<int>(crate_.presets.size());
        const int next = ((crate_.selectedIndex + delta) % n + n) % n;
        if (next != crate_.selectedIndex)
        {
            crate_.selectedIndex = next;
            changed = true;
        }
    }
    if (changed)
    {
        stopCratePreview();
        crateRevision_.fetch_add(1u, std::memory_order_release);
    }
}

void MiniScratchProcessor::selectCrateIndex(int index)
{
    bool changed = false;
    {
        std::scoped_lock lock(crateMutex_);
        if (crate_.presets.empty())
            return;
        const int clamped = std::clamp(index, 0, static_cast<int>(crate_.presets.size()) - 1);
        if (clamped != crate_.selectedIndex)
        {
            crate_.selectedIndex = clamped;
            changed = true;
        }
    }
    if (changed)
    {
        stopCratePreview();
        crateRevision_.fetch_add(1u, std::memory_order_release);
    }
}

void MiniScratchProcessor::stopCratePreview()
{
    engine_.stopPreview();
    previewingPresetIndex_ = -1;
}

void MiniScratchProcessor::togglePreviewSelectedPreset()
{
    DeckPreset preset {};
    juce::File crateDir;
    int selIdx = -1;
    {
        std::scoped_lock lock(crateMutex_);
        if (crate_.presets.empty())
            return;
        selIdx = std::clamp(crate_.selectedIndex, 0, static_cast<int>(crate_.presets.size()) - 1);
        preset = crate_.presets[static_cast<size_t>(selIdx)];
        crateDir = crateFile_.exists() ? crateFile_.getParentDirectory() : ConfigStore::getDefaultUserDataDir();
    }

    if (engine_.isPreviewPlaying() && previewingPresetIndex_ == selIdx)
    {
        stopCratePreview();
        return;
    }

    if (auto sample = CrateStore::resolvePresetSample(preset, crateDir, sampleCache_, currentSampleRate_))
    {
        const double startNorm = (preset.tempCueNorm >= 0.0)
                                     ? preset.tempCueNorm
                                     : (preset.hotCues[0] >= 0.0 ? preset.hotCues[0] : 0.0);
        previewingPresetIndex_ = selIdx;
        engine_.startPreview(sample, startNorm);
    }
}

bool MiniScratchProcessor::loadPresetToDeck(int deckIndex, int presetIndex)
{
    if (deckIndex < 0 || deckIndex > 1)
        return false;

    DeckPreset preset {};
    juce::File crateDir;
    {
        std::scoped_lock lock(crateMutex_);
        if (presetIndex < 0 || static_cast<size_t>(presetIndex) >= crate_.presets.size())
            return false;
        preset = crate_.presets[static_cast<size_t>(presetIndex)];
        crateDir = crateFile_.exists() ? crateFile_.getParentDirectory() : ConfigStore::getDefaultUserDataDir();
        deckPadLabels_[static_cast<size_t>(deckIndex)] = preset.padLabels;
        activeDeckPresets_[static_cast<size_t>(deckIndex)] = presetIndex;
        crate_.activeDeckPresets[static_cast<size_t>(deckIndex)] = presetIndex;
    }

    stopCratePreview();

    auto sample = CrateStore::resolvePresetSample(preset, crateDir, sampleCache_, currentSampleRate_);
    if (sample == nullptr)
        return false;

    loadedFiles_[static_cast<size_t>(deckIndex)] =
        (preset.audioKind == PresetAudioKind::File) ? CrateStore::resolveAudioFile(preset, crateDir) : juce::File {};

    engine_.deck(deckIndex).applyPreset(preset, sample);
    auto xfCfg = engine_.crossfader().getConfig();
    if (deckIndex == 0)
        xfCfg.deck1UseCrossfader = preset.routeToCrossfader;
    else
        xfCfg.cutBeat = preset.routeToCrossfader;
    engine_.crossfader().setConfig(xfCfg);

    syncEngineToParameters();
    engine_.triggerPflAudioCue(1, deckIndex == 0 ? 1046.0f : 784.0f);
    crateRevision_.fetch_add(1u, std::memory_order_release);
    return true;
}

bool MiniScratchProcessor::loadSelectedPresetToDeck(int deckIndex)
{
    return loadPresetToDeck(deckIndex, getSelectedCrateIndex());
}

int MiniScratchProcessor::addOrUpdatePreset(const DeckPreset& preset, int replaceIndex)
{
    const auto shared = captureLiveSharedConfig();
    int idx = -1;
    {
        std::scoped_lock lock(crateMutex_);
        if (replaceIndex >= 0 && static_cast<size_t>(replaceIndex) < crate_.presets.size())
        {
            crate_.presets[static_cast<size_t>(replaceIndex)] = preset;
            idx = replaceIndex;
        }
        else
        {
            crate_.presets.push_back(preset);
            idx = static_cast<int>(crate_.presets.size()) - 1;
        }
        crate_.selectedIndex = idx;
        crate_.sharedConfig = shared;
        crate_.hasSharedConfig = true;
        crate_.activeDeckPresets = activeDeckPresets_;
        if (crateFile_ != juce::File {})
            (void) CrateStore::saveToFile(crateFile_, crate_);
    }
    crateRevision_.fetch_add(1u, std::memory_order_release);
    return idx;
}

int MiniScratchProcessor::captureDeckAsPreset(int deckIndex, const juce::String& name)
{
    const int d = (deckIndex == 0) ? 0 : 1;
    const auto crateDir = crateFile_.exists() ? crateFile_.getParentDirectory() : ConfigStore::getDefaultUserDataDir();
    const auto labels = getDeckPadLabels(d);
    const auto xfCfg = engine_.crossfader().getConfig();
    const bool routeToXf = (d == 0) ? xfCfg.deck1UseCrossfader : xfCfg.cutBeat;
    const auto captured = CrateStore::captureFromDeck(engine_.deck(d),
                                                      loadedFiles_[static_cast<size_t>(d)],
                                                      labels,
                                                      crateDir,
                                                      name,
                                                      routeToXf);
    return addOrUpdatePreset(captured, -1);
}

bool MiniScratchProcessor::deletePresetAt(int index)
{
    const auto shared = captureLiveSharedConfig();
    bool deleted = false;
    {
        std::scoped_lock lock(crateMutex_);
        if (crate_.presets.size() > 1 && index >= 0 && static_cast<size_t>(index) < crate_.presets.size())
        {
            crate_.presets.erase(crate_.presets.begin() + index);
            const int maxIdx = static_cast<int>(crate_.presets.size()) - 1;
            crate_.selectedIndex = std::clamp(crate_.selectedIndex, 0, maxIdx);
            activeDeckPresets_[0] = std::clamp(activeDeckPresets_[0], 0, maxIdx);
            activeDeckPresets_[1] = std::clamp(activeDeckPresets_[1], 0, maxIdx);
            crate_.activeDeckPresets = activeDeckPresets_;
            crate_.sharedConfig = shared;
            crate_.hasSharedConfig = true;
            if (crateFile_ != juce::File {})
                (void) CrateStore::saveToFile(crateFile_, crate_);
            deleted = true;
        }
    }
    if (deleted)
    {
        stopCratePreview();
        crateRevision_.fetch_add(1u, std::memory_order_release);
    }
    return deleted;
}

bool MiniScratchProcessor::movePreset(int fromIndex, int toIndex)
{
    const auto shared = captureLiveSharedConfig();
    bool moved = false;
    {
        std::scoped_lock lock(crateMutex_);
        const int n = static_cast<int>(crate_.presets.size());
        if (fromIndex >= 0 && fromIndex < n && toIndex >= 0 && toIndex < n && fromIndex != toIndex)
        {
            auto item = std::move(crate_.presets[static_cast<size_t>(fromIndex)]);
            crate_.presets.erase(crate_.presets.begin() + fromIndex);
            crate_.presets.insert(crate_.presets.begin() + toIndex, std::move(item));
            crate_.selectedIndex = toIndex;
            crate_.sharedConfig = shared;
            crate_.hasSharedConfig = true;
            crate_.activeDeckPresets = activeDeckPresets_;
            if (crateFile_ != juce::File {})
                (void) CrateStore::saveToFile(crateFile_, crate_);
            moved = true;
        }
    }
    if (moved)
        crateRevision_.fetch_add(1u, std::memory_order_release);
    return moved;
}

std::shared_ptr<const LoadedSample> MiniScratchProcessor::resolvePresetSampleForUi(const DeckPreset& preset)
{
    const auto crateDir = crateFile_.exists() ? crateFile_.getParentDirectory() : ConfigStore::getDefaultUserDataDir();
    return CrateStore::resolvePresetSample(preset, crateDir, sampleCache_, currentSampleRate_);
}

// ==============================================================================
// Standalone Audio Output Pair Routing (Main Out & Cue / PFL Out)
// ==============================================================================
void MiniScratchProcessor::setStandaloneOutputRouting(int mainPairIndex, int cuePairIndex, bool persist)
{
    standaloneMainOutPair_.store(std::max(0, mainPairIndex), std::memory_order_relaxed);
    standaloneCueOutPair_.store(cuePairIndex < 0 ? -1 : cuePairIndex, std::memory_order_relaxed);
    if (persist)
        saveStandaloneAudioRouting();
}

void MiniScratchProcessor::loadStandaloneAudioRouting()
{
    const auto f = ConfigStore::getDefaultUserDataDir().getChildFile("audio_routing.json");
    if (! f.existsAsFile())
        return;

    const auto parsed = juce::JSON::parse(f.loadFileAsString());
    if (const auto* obj = parsed.getDynamicObject())
    {
        const int mainP = obj->hasProperty("mainOutPair") ? static_cast<int>(obj->getProperty("mainOutPair")) : 0;
        const int cueP = obj->hasProperty("cueOutPair") ? static_cast<int>(obj->getProperty("cueOutPair")) : 1;
        setStandaloneOutputRouting(mainP, cueP, false);
    }
}

void MiniScratchProcessor::saveStandaloneAudioRouting() const
{
    const auto f = ConfigStore::getDefaultUserDataDir().getChildFile("audio_routing.json");
    (void) f.getParentDirectory().createDirectory();
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("mainOutPair", standaloneMainOutPair_.load(std::memory_order_relaxed));
    obj->setProperty("cueOutPair", standaloneCueOutPair_.load(std::memory_order_relaxed));
    (void) f.replaceWithText(juce::JSON::toString(juce::var(obj.release()), false));
}

void MiniScratchProcessor::processDeferredHardwareRequests()
{
    // 1. Hardware Browse Wheel Turn -> scroll active Virtual Crate preset queue
    const int browseDelta = engine_.consumePendingBrowseDelta();
    if (browseDelta != 0)
        scrollCrateSelection(browseDelta);

    // 2. Hardware Browse Push -> toggle audio preview of highlighted Virtual Crate preset
    if (engine_.consumePendingBrowsePush())
        togglePreviewSelectedPreset();

    // 3. Hardware Load 1 / Load 2 -> load highlighted Virtual Crate preset onto Deck 1 or Deck 2
    const int loadDeck = engine_.consumePendingLoadDeck();
    if (loadDeck == 0 || loadDeck == 1)
        (void) loadSelectedPresetToDeck(loadDeck);

    // 4. Hardware Shift + Load 2 -> load a random preset from the active Virtual Crate onto Deck 1
    if (engine_.consumePendingRandomSample())
    {
        const auto snap = getCrateSnapshot();
        if (! snap.presets.empty())
        {
            static thread_local std::mt19937 rng(std::random_device {}());
            std::uniform_int_distribution<int> dist(0, static_cast<int>(snap.presets.size()) - 1);
            const int rIdx = dist(rng);
            selectCrateIndex(rIdx);
            (void) loadPresetToDeck(0, rIdx);
        }
    }

    // 5. Hardware Shift + Cue -> WAV session recording toggle
    if (engine_.consumePendingRecordToggle())
        toggleSessionRecording();
}

juce::String MiniScratchProcessor::getHardwareStatusText() const
{
    if (getInputMode() == InputMode::MidiDawRecord)
    {
        const auto ledName = directMidi_.getConnectedDeviceName();
        return ledName.isNotEmpty()
                   ? (juce::String::fromUTF8("MIDI DAW MODE \xc2\xb7 LEDs: ") + ledName)
                   : "MIDI DAW MODE (Host MIDI In)";
    }

    if (hidTransport_.isOpen())
        return juce::String::fromUTF8("HID DIRECT \xc2\xb7 ") + juce::String(hidTransport_.getConnectedProductName());
    if (directMidi_.isInputOpen())
        return juce::String::fromUTF8("DIRECT MIDI \xc2\xb7 ") + directMidi_.getConnectedDeviceName();
    return juce::String::fromUTF8("HID/DIRECT \xc2\xb7 Waiting for Mixtrack Go...");
}

void MiniScratchProcessor::timerCallback()
{
    // Hot-plug monitor every ~0.5 s: detects MixTrack Go plugged in while running and immediately
    // turns off the demo attract lightshow (F0 7E 00 06 01 F7) + syncs knob/fader dump & LEDs!
    if (++hotplugTickCounter_ >= 15)
    {
        hotplugTickCounter_ = 0;
        const bool isStandalone = (wrapperType == wrapperType_Standalone);
        const bool wantInput = (getInputMode() == InputMode::HidDirect) || isStandalone;
        (void) directMidi_.pollHotPlug(hwMap_.getProfile().deviceNameMatch, wantInput, true);
    }

    // Mirror live hardware knobs/faders/buttons back to APVTS so UI & DAW automation stay in sync
    syncEngineToParameters();

    // Sync hardware LEDs at 30 Hz without touching the audio thread
    directMidi_.syncHardwareLeds(engine_.getLedState());

    // Handle deferred non-RT Virtual Crate Browse/Preview/Load & Recording requests
    processDeferredHardwareRequests();
}

} // namespace miniscratch

#if ! defined(MINISCRATCH_TESTING)
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new miniscratch::MiniScratchProcessor();
}
#endif
