// SPDX-License-Identifier: GPL-3.0-or-later
#include "CrateStore.h"

#include "../dsp/ScratchDeck.h"
#include "../dsp/ScratchEngine.h"

#include <algorithm>
#include <cmath>

namespace miniscratch
{

namespace
{
[[nodiscard]] juce::String audioKindToString(PresetAudioKind kind)
{
    switch (kind)
    {
        case PresetAudioKind::File:           return "file";
        case PresetAudioKind::BuiltinScratch: return "builtin_scratch";
        case PresetAudioKind::BuiltinLooper:  return "builtin_looper";
    }
    return "builtin_scratch";
}

[[nodiscard]] PresetAudioKind audioKindFromString(const juce::String& s) noexcept
{
    if (s.equalsIgnoreCase("file"))
        return PresetAudioKind::File;
    if (s.equalsIgnoreCase("builtin_looper"))
        return PresetAudioKind::BuiltinLooper;
    return PresetAudioKind::BuiltinScratch;
}

[[nodiscard]] juce::var presetToVar(const DeckPreset& p)
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("id", p.id);
    root->setProperty("name", p.name);
    root->setProperty("tags", p.tags);

    auto audio = std::make_unique<juce::DynamicObject>();
    audio->setProperty("kind", audioKindToString(p.audioKind));
    audio->setProperty("path", p.audioPath);
    audio->setProperty("bpm", p.bpm);
    root->setProperty("audioSource", juce::var(audio.release()));

    auto cues = std::make_unique<juce::DynamicObject>();
    juce::Array<juce::var> hcArr;
    juce::Array<juce::var> lblArr;
    for (size_t i = 0; i < 4; ++i)
    {
        hcArr.add(p.hotCues[i]);
        lblArr.add(p.padLabels[i]);
    }
    cues->setProperty("hotCues", hcArr);
    cues->setProperty("padLabels", lblArr);
    cues->setProperty("tempCueNorm", p.tempCueNorm);
    cues->setProperty("loopWholeTrack", p.loopWholeTrack);
    cues->setProperty("initialSliceLoopPad", p.initialSliceLoopPad);
    root->setProperty("cuePoints", juce::var(cues.release()));

    auto pitch = std::make_unique<juce::DynamicObject>();
    pitch->setProperty("mode", p.pitchMode == PitchMode::Octave ? "octave" : "percent");
    pitch->setProperty("rangePercent", p.pitchRangePercent);
    pitch->setProperty("octaveRange", p.pitchOctaveRange);
    pitch->setProperty("pitchSnap", p.pitchSnapEnabled);
    pitch->setProperty("scale", CrateStore::pitchScaleToString(p.pitchScale));
    pitch->setProperty("polarityInverted", p.pitchPolarityInverted);
    pitch->setProperty("initialPitchNormalized", p.initialPitchNormalized);
    root->setProperty("pitch", juce::var(pitch.release()));

    auto vinyl = std::make_unique<juce::DynamicObject>();
    vinyl->setProperty("slipmatTightness", p.slipmatTightness);
    vinyl->setProperty("brakeTimeSec", p.brakeTimeSec);
    vinyl->setProperty("startTimeSec", p.startTimeSec);
    vinyl->setProperty("jogReverse", p.jogReverse);
    root->setProperty("vinyl", juce::var(vinyl.release()));

    auto mix = std::make_unique<juce::DynamicObject>();
    mix->setProperty("channelLevel", static_cast<double>(p.channelLevel));
    mix->setProperty("filterKnob", static_cast<double>(p.filterKnob));
    mix->setProperty("lowEqMode", p.lowEqMode);
    mix->setProperty("routeToCrossfader", p.routeToCrossfader);
    mix->setProperty("defaultPadBank", CrateStore::padBankToString(p.defaultPadBank));
    juce::Array<juce::var> stemArr;
    juce::Array<juce::var> synthArr;
    for (size_t i = 0; i < 4; ++i)
    {
        stemArr.add(p.stemMuted[i]);
        synthArr.add(p.pitchSynthSemitones[i]);
    }
    mix->setProperty("stemMuted", stemArr);
    mix->setProperty("acapella", p.acapella);
    mix->setProperty("instrumental", p.instrumental);
    mix->setProperty("pitchSynthSemitones", synthArr);
    root->setProperty("mixerAndFx", juce::var(mix.release()));

    return juce::var(root.release());
}

void readPresetAudioSource(const juce::DynamicObject* audio, DeckPreset& p)
{
    if (audio == nullptr)
        return;
    if (audio->hasProperty("kind"))
        p.audioKind = audioKindFromString(audio->getProperty("kind").toString());
    if (audio->hasProperty("path"))
        p.audioPath = audio->getProperty("path").toString();
    if (audio->hasProperty("bpm"))
        p.bpm = std::clamp(static_cast<double>(audio->getProperty("bpm")), 40.0, 220.0);
}

void readPresetCuePoints(const juce::DynamicObject* cues, DeckPreset& p)
{
    if (cues == nullptr)
        return;
    if (const auto* hc = cues->getProperty("hotCues").getArray())
    {
        for (int i = 0; i < std::min(4, hc->size()); ++i)
        {
            const double val = static_cast<double>(hc->getReference(i));
            p.hotCues[static_cast<size_t>(i)] = (val < 0.0) ? -1.0 : std::clamp(val, 0.0, 0.999);
        }
    }
    if (const auto* lbls = cues->getProperty("padLabels").getArray())
    {
        for (int i = 0; i < std::min(4, lbls->size()); ++i)
        {
            const auto txt = lbls->getReference(i).toString();
            if (txt.isNotEmpty())
                p.padLabels[static_cast<size_t>(i)] = txt;
        }
    }
    if (cues->hasProperty("tempCueNorm"))
        p.tempCueNorm = std::clamp(static_cast<double>(cues->getProperty("tempCueNorm")), 0.0, 0.999);
    if (cues->hasProperty("loopWholeTrack"))
        p.loopWholeTrack = static_cast<bool>(cues->getProperty("loopWholeTrack"));
    if (cues->hasProperty("initialSliceLoopPad"))
        p.initialSliceLoopPad = std::clamp(static_cast<int>(cues->getProperty("initialSliceLoopPad")), -1, 3);
}

void readPresetPitch(const juce::DynamicObject* pitch, DeckPreset& p)
{
    if (pitch == nullptr)
        return;
    if (pitch->hasProperty("mode"))
        p.pitchMode = pitch->getProperty("mode").toString().equalsIgnoreCase("octave")
                          ? PitchMode::Octave
                          : PitchMode::Percent;
    if (pitch->hasProperty("rangePercent"))
        p.pitchRangePercent = std::clamp(static_cast<double>(pitch->getProperty("rangePercent")), 4.0, 100.0);
    if (pitch->hasProperty("octaveRange"))
        p.pitchOctaveRange = std::clamp(static_cast<int>(pitch->getProperty("octaveRange")), 1, 6);
    if (pitch->hasProperty("pitchSnap"))
        p.pitchSnapEnabled = static_cast<bool>(pitch->getProperty("pitchSnap"));
    if (pitch->hasProperty("scale"))
        p.pitchScale = CrateStore::pitchScaleFromString(pitch->getProperty("scale").toString());
    if (pitch->hasProperty("polarityInverted"))
        p.pitchPolarityInverted = static_cast<bool>(pitch->getProperty("polarityInverted"));
    if (pitch->hasProperty("initialPitchNormalized"))
        p.initialPitchNormalized = std::clamp(static_cast<double>(pitch->getProperty("initialPitchNormalized")), -1.0, 1.0);
}

void readPresetVinyl(const juce::DynamicObject* vinyl, DeckPreset& p)
{
    if (vinyl == nullptr)
        return;
    if (vinyl->hasProperty("slipmatTightness"))
        p.slipmatTightness = std::clamp(static_cast<double>(vinyl->getProperty("slipmatTightness")), 0.0, 1.0);
    if (vinyl->hasProperty("brakeTimeSec"))
        p.brakeTimeSec = std::clamp(static_cast<double>(vinyl->getProperty("brakeTimeSec")), 0.02, 4.0);
    if (vinyl->hasProperty("startTimeSec"))
        p.startTimeSec = std::clamp(static_cast<double>(vinyl->getProperty("startTimeSec")), 0.01, 2.0);
    if (vinyl->hasProperty("jogReverse"))
        p.jogReverse = static_cast<bool>(vinyl->getProperty("jogReverse"));
}

void readPresetMixerAndFx(const juce::DynamicObject* mix, DeckPreset& p)
{
    if (mix == nullptr)
        return;
    if (mix->hasProperty("channelLevel"))
        p.channelLevel = std::clamp(static_cast<float>(static_cast<double>(mix->getProperty("channelLevel"))), 0.0f, 1.0f);
    if (mix->hasProperty("filterKnob"))
        p.filterKnob = std::clamp(static_cast<float>(static_cast<double>(mix->getProperty("filterKnob"))), -1.0f, 1.0f);
    if (mix->hasProperty("lowEqMode"))
        p.lowEqMode = static_cast<bool>(mix->getProperty("lowEqMode"));
    if (mix->hasProperty("routeToCrossfader"))
        p.routeToCrossfader = static_cast<bool>(mix->getProperty("routeToCrossfader"));
    if (mix->hasProperty("defaultPadBank"))
        p.defaultPadBank = CrateStore::padBankFromString(mix->getProperty("defaultPadBank").toString());
    if (const auto* sm = mix->getProperty("stemMuted").getArray())
    {
        for (int i = 0; i < std::min(4, sm->size()); ++i)
            p.stemMuted[static_cast<size_t>(i)] = static_cast<bool>(sm->getReference(i));
    }
    if (mix->hasProperty("acapella"))
        p.acapella = static_cast<bool>(mix->getProperty("acapella"));
    if (mix->hasProperty("instrumental"))
        p.instrumental = static_cast<bool>(mix->getProperty("instrumental"));
    if (const auto* ps = mix->getProperty("pitchSynthSemitones").getArray())
    {
        for (int i = 0; i < std::min(4, ps->size()); ++i)
            p.pitchSynthSemitones[static_cast<size_t>(i)] = std::clamp(static_cast<int>(ps->getReference(i)), -24, 24);
    }
}

[[nodiscard]] DeckPreset presetFromVar(const juce::var& v, int fallbackIndex)
{
    DeckPreset p {};
    p.id = "preset-" + juce::String(fallbackIndex + 1);
    p.name = "Preset " + juce::String(fallbackIndex + 1);

    const auto* obj = v.getDynamicObject();
    if (obj == nullptr)
        return p;

    if (obj->hasProperty("id"))
        p.id = obj->getProperty("id").toString();
    if (obj->hasProperty("name"))
        p.name = obj->getProperty("name").toString();
    if (obj->hasProperty("tags"))
        p.tags = obj->getProperty("tags").toString();

    readPresetAudioSource(obj->getProperty("audioSource").getDynamicObject(), p);
    readPresetCuePoints(obj->getProperty("cuePoints").getDynamicObject(), p);
    readPresetPitch(obj->getProperty("pitch").getDynamicObject(), p);
    readPresetVinyl(obj->getProperty("vinyl").getDynamicObject(), p);
    readPresetMixerAndFx(obj->getProperty("mixerAndFx").getDynamicObject(), p);

    return p;
}
} // namespace

juce::String CrateStore::padBankToString(PadBank bank)
{
    switch (bank)
    {
        case PadBank::HotCues:    return "HotCues";
        case PadBank::LoopsGo:    return "LoopsGo";
        case PadBank::PadFxGo:    return "PadFxGo";
        case PadBank::PitchSynth: return "PitchSynth";
        case PadBank::Stems:      return "Stems";
    }
    return "HotCues";
}

PadBank CrateStore::padBankFromString(const juce::String& s) noexcept
{
    if (s.equalsIgnoreCase("LoopsGo"))    return PadBank::LoopsGo;
    if (s.equalsIgnoreCase("PadFxGo"))    return PadBank::PadFxGo;
    if (s.equalsIgnoreCase("PitchSynth")) return PadBank::PitchSynth;
    if (s.equalsIgnoreCase("Stems"))      return PadBank::Stems;
    return PadBank::HotCues;
}

juce::String CrateStore::pitchScaleToString(PitchScale scale)
{
    const auto idx = static_cast<size_t>(std::clamp(static_cast<int>(scale), 0, PitchQuantizer::kNumScales - 1));
    return PitchQuantizer::kScaleNames[idx];
}

PitchScale CrateStore::pitchScaleFromString(const juce::String& s) noexcept
{
    for (int i = 0; i < PitchQuantizer::kNumScales; ++i)
    {
        if (s.equalsIgnoreCase(PitchQuantizer::kScaleNames[static_cast<size_t>(i)]))
            return static_cast<PitchScale>(i);
    }
    return PitchScale::Chromatic;
}

CrateProject CrateStore::createDefaultStarterCrate()
{
    CrateProject crate {};
    crate.schemaVersion = 2;
    crate.name = "Default Battle Crate";
    crate.selectedIndex = 0;
    crate.activeDeckPresets = { 0, 1 };
    crate.hasSharedConfig = true;
    crate.sharedConfig = SharedConsoleConfig {};

    // 1. Classic Skipless Scratch Sentence (Ultra-Pitch ±100%, tight battle slipmat)
    {
        DeckPreset p {};
        p.id = "starter-skipless-01";
        p.name = "01 - Skipless Scratch Sentence";
        p.tags = "scratch,skipless";
        p.audioKind = PresetAudioKind::BuiltinScratch;
        p.bpm = 92.0;
        p.hotCues = { 0.0, 0.25, 0.50, 0.75 };
        p.padLabels = { "C1 AHH", "C2 FRESH", "C3 BEEP", "C4 YEAH" };
        p.pitchMode = PitchMode::Percent;
        p.pitchRangePercent = 100.0;
        p.slipmatTightness = 0.85;
        p.brakeTimeSec = 0.28;
        p.channelLevel = 0.9f;
        crate.presets.push_back(std::move(p));
    }

    // 2. 92 BPM 4-Stem Boom-Bap Looper (classic ±8% Technics tempo range)
    {
        DeckPreset p {};
        p.id = "starter-boombap-02";
        p.name = "02 - 92 BPM 4-Stem Boom-Bap";
        p.tags = "beat,looper,stems";
        p.audioKind = PresetAudioKind::BuiltinLooper;
        p.bpm = 92.0;
        p.hotCues = { 0.0, 0.25, 0.50, 0.75 };
        p.padLabels = { "BAR 1", "BAR 2", "BAR 3", "BAR 4" };
        p.pitchMode = PitchMode::Percent;
        p.pitchRangePercent = 8.0;
        p.slipmatTightness = 0.85;
        p.brakeTimeSec = 0.40;
        p.channelLevel = 0.85f;
        p.routeToCrossfader = false; // Beat deck passes through continuously by default (toggle XFADE anytime!)
        crate.presets.push_back(std::move(p));
    }

    // 3. Blues Octave Tone-Play Scratch (±2 Octaves, Fretted Blues Scale, Up = Higher Pitch!)
    {
        DeckPreset p {};
        p.id = "starter-blues-octave-03";
        p.name = "03 - Blues Octave Tone-Scratch";
        p.tags = "tone,octave,blues";
        p.audioKind = PresetAudioKind::BuiltinScratch;
        p.bpm = 92.0;
        p.hotCues = { 0.50, 0.0, 0.25, 0.75 };
        p.padLabels = { "C1 TONE", "C2 AHH", "C3 FRESH", "C4 YEAH" };
        p.tempCueNorm = 0.50;
        p.initialSliceLoopPad = 0; // Auto-loops the sustained tone slice!
        p.pitchMode = PitchMode::Octave;
        p.pitchOctaveRange = 2;
        p.pitchSnapEnabled = true;
        p.pitchScale = PitchScale::Blues;
        p.pitchPolarityInverted = true;
        p.brakeTimeSec = 0.95;
        p.channelLevel = 0.9f;
        crate.presets.push_back(std::move(p));
    }

    // 4. Slow Tape-Stop AHH Slice Loop (Slice 1 locked + dramatic 1.8s tape stop!)
    {
        DeckPreset p {};
        p.id = "starter-tapestop-04";
        p.name = "04 - Tape-Stop AHH Slice Loop";
        p.tags = "scratch,tapestop,loop";
        p.audioKind = PresetAudioKind::BuiltinScratch;
        p.bpm = 92.0;
        p.hotCues = { 0.0, 0.25, 0.50, 0.75 };
        p.padLabels = { "C1 AHH", "C2 FRESH", "C3 BEEP", "C4 YEAH" };
        p.initialSliceLoopPad = 0;
        p.pitchMode = PitchMode::Octave;
        p.pitchOctaveRange = 3;
        p.pitchSnapEnabled = true;
        p.pitchScale = PitchScale::MinorChord;
        p.pitchPolarityInverted = true;
        p.brakeTimeSec = 1.80;
        p.channelLevel = 0.9f;
        crate.presets.push_back(std::move(p));
    }

    return crate;
}

namespace
{
[[nodiscard]] juce::var sharedConfigToVar(const SharedConsoleConfig& c)
{
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("mainLevel", static_cast<double>(c.mainLevel));
    obj->setProperty("cueLevel", static_cast<double>(c.cueLevel));
    obj->setProperty("cutInLag", static_cast<double>(c.cutInLag));
    obj->setProperty("calMin", static_cast<double>(c.calMin));
    obj->setProperty("calMax", static_cast<double>(c.calMax));
    obj->setProperty("curveMode", static_cast<int>(c.curveMode));
    obj->setProperty("hamster", c.hamster);
    obj->setProperty("mixMode", c.mixMode);
    obj->setProperty("deck1UseCrossfader", c.deck1UseCrossfader);
    obj->setProperty("cutBeat", c.cutBeat);
    obj->setProperty("faderStart", c.faderStart);
    obj->setProperty("flipMode", c.flipMode);
    obj->setProperty("fadeFxArmed", c.fadeFxArmed);
    obj->setProperty("fadeFxPreset", static_cast<int>(c.fadeFxPreset));
    obj->setProperty("topology", static_cast<int>(c.topology));
    obj->setProperty("hostBpm", c.hostBpm);
    return juce::var(obj.release());
}

[[nodiscard]] SharedConsoleConfig sharedConfigFromVar(const juce::var& v)
{
    SharedConsoleConfig c {};
    const auto* obj = v.getDynamicObject();
    if (obj == nullptr)
        return c;

    auto readD = [&](const char* k, double def) {
        return obj->hasProperty(k) ? static_cast<double>(obj->getProperty(k)) : def;
    };
    auto readB = [&](const char* k, bool def) {
        return obj->hasProperty(k) ? static_cast<bool>(obj->getProperty(k)) : def;
    };
    auto readI = [&](const char* k, int def) {
        return obj->hasProperty(k) ? static_cast<int>(obj->getProperty(k)) : def;
    };

    c.mainLevel = std::clamp(static_cast<float>(readD("mainLevel", c.mainLevel)), 0.0f, 1.0f);
    c.cueLevel = std::clamp(static_cast<float>(readD("cueLevel", c.cueLevel)), 0.0f, 1.0f);
    c.cutInLag = std::clamp(static_cast<float>(readD("cutInLag", c.cutInLag)), 0.005f, 0.50f);
    c.calMin = std::clamp(static_cast<float>(readD("calMin", c.calMin)), 0.0f, 0.45f);
    c.calMax = std::clamp(static_cast<float>(readD("calMax", c.calMax)), 0.55f, 1.0f);
    c.curveMode = static_cast<BattleCrossfader::CurveMode>(std::clamp(readI("curveMode", 0), 0, 2));
    c.hamster = readB("hamster", c.hamster);
    c.mixMode = obj->hasProperty("mixMode") ? readB("mixMode", c.mixMode) : readB("dualSideCut", c.mixMode);
    c.deck1UseCrossfader = readB("deck1UseCrossfader", c.deck1UseCrossfader);
    c.cutBeat = readB("cutBeat", c.cutBeat);
    c.faderStart = readB("faderStart", c.faderStart);
    c.flipMode = readB("flipMode", c.flipMode);
    c.fadeFxArmed = readB("fadeFxArmed", c.fadeFxArmed);
    c.fadeFxPreset = static_cast<BattleFXRack::FadeFxPreset>(std::clamp(readI("fadeFxPreset", 0), 0, 3));
    c.topology = static_cast<DeckTopology>(std::clamp(readI("topology", 0), 0, 1));
    c.hostBpm = std::clamp(readD("hostBpm", c.hostBpm), 40.0, 220.0);
    return c;
}
} // namespace

juce::String CrateStore::toJsonString(const CrateProject& project)
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", std::max(2, project.schemaVersion));
    root->setProperty("name", project.name);
    root->setProperty("selectedIndex", project.selectedIndex);

    juce::Array<juce::var> activeArr;
    activeArr.add(project.activeDeckPresets[0]);
    activeArr.add(project.activeDeckPresets[1]);
    root->setProperty("activeDeckPresets", activeArr);

    if (project.hasSharedConfig)
        root->setProperty("sharedConfig", sharedConfigToVar(project.sharedConfig));

    juce::Array<juce::var> arr;
    for (const auto& p : project.presets)
        arr.add(presetToVar(p));
    root->setProperty("presets", arr);

    return juce::JSON::toString(juce::var(root.release()), false);
}

CrateProject CrateStore::fromJsonString(const juce::String& jsonText)
{
    const auto parsed = juce::JSON::parse(jsonText);
    const auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return createDefaultStarterCrate();

    CrateProject crate {};
    if (obj->hasProperty("schemaVersion"))
        crate.schemaVersion = static_cast<int>(obj->getProperty("schemaVersion"));
    if (obj->hasProperty("name"))
        crate.name = obj->getProperty("name").toString();

    if (const auto* arr = obj->getProperty("presets").getArray())
    {
        crate.presets.reserve(static_cast<size_t>(arr->size()));
        for (int i = 0; i < arr->size(); ++i)
            crate.presets.push_back(presetFromVar(arr->getReference(i), i));
    }

    if (crate.presets.empty())
        return createDefaultStarterCrate();

    const int maxIdx = static_cast<int>(crate.presets.size()) - 1;
    if (obj->hasProperty("selectedIndex"))
        crate.selectedIndex = std::clamp(static_cast<int>(obj->getProperty("selectedIndex")), 0, maxIdx);

    crate.activeDeckPresets = { 0, std::min(1, maxIdx) };
    if (const auto* activeArr = obj->getProperty("activeDeckPresets").getArray())
    {
        for (int i = 0; i < std::min(2, activeArr->size()); ++i)
            crate.activeDeckPresets[static_cast<size_t>(i)] =
                std::clamp(static_cast<int>(activeArr->getReference(i)), 0, maxIdx);
    }

    if (obj->hasProperty("sharedConfig"))
    {
        crate.hasSharedConfig = true;
        crate.sharedConfig = sharedConfigFromVar(obj->getProperty("sharedConfig"));
    }

    return crate;
}

bool CrateStore::saveToFile(const juce::File& file, const CrateProject& project)
{
    (void) file.getParentDirectory().createDirectory();
    return file.replaceWithText(toJsonString(project));
}

CrateProject CrateStore::loadFromFile(const juce::File& file)
{
    if (! file.existsAsFile())
        return createDefaultStarterCrate();
    return fromJsonString(file.loadFileAsString());
}

juce::File CrateStore::resolveAudioFile(const DeckPreset& preset, const juce::File& crateDir)
{
    if (preset.audioPath.isEmpty())
        return {};
    if (juce::File::isAbsolutePath(preset.audioPath))
        return juce::File(preset.audioPath);
    return crateDir.getChildFile(preset.audioPath);
}

juce::String CrateStore::makePortableAudioPath(const juce::File& audioFile, const juce::File& crateDir)
{
    if (! audioFile.exists())
        return {};
    if (crateDir.exists() && audioFile.isAChildOf(crateDir))
        return audioFile.getRelativePathFrom(crateDir);
    return audioFile.getFullPathName();
}

std::shared_ptr<const LoadedSample> CrateStore::resolvePresetSample(const DeckPreset& preset,
                                                                    const juce::File& crateDir,
                                                                    SampleCache& cache,
                                                                    double sampleRate)
{
    if (preset.audioKind == PresetAudioKind::File && preset.audioPath.isNotEmpty())
    {
        const auto resolved = resolveAudioFile(preset, crateDir);
        if (resolved.exists())
        {
            if (auto loaded = cache.loadFromFile(resolved))
            {
                auto copy = std::make_shared<LoadedSample>(*loaded);
                copy->bpm = preset.bpm;
                copy->defaultHotCues = preset.hotCues;
                return copy;
            }
        }
    }

    if (preset.audioKind == PresetAudioKind::BuiltinLooper)
    {
        auto s = SampleCache::createStarterBoomBapLooper(sampleRate, preset.bpm);
        auto copy = std::make_shared<LoadedSample>(*s);
        copy->name = preset.name;
        copy->defaultHotCues = preset.hotCues;
        return copy;
    }

    auto s = SampleCache::createStarterScratchSentence(sampleRate);
    auto copy = std::make_shared<LoadedSample>(*s);
    copy->name = preset.name;
    copy->bpm = preset.bpm;
    copy->defaultHotCues = preset.hotCues;
    return copy;
}

DeckPreset CrateStore::captureFromDeck(const ScratchDeck& deck,
                                       const juce::File& loadedFile,
                                       const std::array<juce::String, 4>& padLabels,
                                       const juce::File& crateDir,
                                       const juce::String& presetName,
                                       bool routeToCrossfader)
{
    const auto snap = deck.getUiSnapshot();
    const auto vc = deck.vinyl().getConfig();

    DeckPreset p {};
    p.id = "preset-" + juce::String::toHexString(juce::Time::currentTimeMillis());
    p.name = presetName.isNotEmpty() ? presetName : "Captured Deck Preset";
    p.tags = "captured";

    if (loadedFile.exists())
    {
        p.audioKind = PresetAudioKind::File;
        p.audioPath = makePortableAudioPath(loadedFile, crateDir);
    }
    else
    {
        auto curSample = deck.getCurrentSampleShared();
        p.audioKind = (curSample != nullptr && curSample->hasFourStems)
                          ? PresetAudioKind::BuiltinLooper
                          : PresetAudioKind::BuiltinScratch;
    }

    p.bpm = snap.bpm;
    p.hotCues = snap.hotCues;
    p.padLabels = padLabels;
    p.tempCueNorm = (snap.hotCues[0] >= 0.0) ? snap.hotCues[0] : 0.0;
    p.loopWholeTrack = deck.isLoopWholeTrack();
    p.initialSliceLoopPad = snap.sliceLoopPad;

    p.pitchMode = snap.pitchMode;
    p.pitchRangePercent = snap.pitchRangePercent;
    p.pitchOctaveRange = snap.pitchOctaveRange;
    p.pitchSnapEnabled = snap.pitchSnapEnabled;
    p.pitchScale = snap.pitchScale;
    p.pitchPolarityInverted = snap.pitchPolarityInverted;
    p.initialPitchNormalized = snap.pitchNormalized;

    p.slipmatTightness = vc.slipmatTightness;
    p.brakeTimeSec = vc.brakeTimeSec;
    p.startTimeSec = vc.startTimeSec;
    p.jogReverse = vc.jogReverse;

    p.channelLevel = snap.channelLevel;
    p.filterKnob = snap.filterKnob;
    p.lowEqMode = snap.lowEqMode;
    p.routeToCrossfader = routeToCrossfader;
    p.defaultPadBank = snap.activePadBank;
    p.stemMuted = snap.stemMuted;
    p.acapella = snap.acapella;
    p.instrumental = snap.instrumental;
    for (int i = 0; i < 4; ++i)
        p.pitchSynthSemitones[static_cast<size_t>(i)] = deck.pitchSynth().getPadSemitone(i);

    return p;
}

SharedConsoleConfig CrateStore::captureSharedConfig(const ScratchEngine& engine) noexcept
{
    const auto xf = engine.crossfader().getConfig();
    SharedConsoleConfig cfg {};
    cfg.mainLevel = engine.getMainLevel();
    cfg.cueLevel = engine.getCueLevel();
    cfg.cutInLag = xf.cutInLag;
    cfg.calMin = xf.calMin;
    cfg.calMax = xf.calMax;
    cfg.curveMode = xf.curveMode;
    cfg.hamster = xf.hamster;
    cfg.mixMode = xf.mixMode;
    cfg.deck1UseCrossfader = xf.deck1UseCrossfader;
    cfg.cutBeat = xf.cutBeat;
    cfg.faderStart = xf.faderStart;
    cfg.flipMode = engine.isFlipMode();
    cfg.fadeFxArmed = engine.deck(0).fx().isFadeFxArmed();
    cfg.fadeFxPreset = engine.deck(0).fx().getFadeFxPreset();
    cfg.topology = engine.getTopology();
    cfg.hostBpm = engine.getHostBpm();
    return cfg;
}

void CrateStore::applySharedConfig(ScratchEngine& engine, const SharedConsoleConfig& cfg) noexcept
{
    auto xf = engine.crossfader().getConfig();
    xf.cutInLag = cfg.cutInLag;
    xf.calMin = cfg.calMin;
    xf.calMax = cfg.calMax;
    xf.curveMode = cfg.curveMode;
    xf.hamster = cfg.hamster;
    xf.mixMode = cfg.mixMode;
    xf.deck1UseCrossfader = cfg.deck1UseCrossfader;
    xf.cutBeat = cfg.cutBeat;
    xf.faderStart = cfg.faderStart;
    engine.crossfader().setConfig(xf);

    engine.setMainLevel(cfg.mainLevel);
    engine.setCueLevel(cfg.cueLevel);
    engine.setFlipMode(cfg.flipMode);
    engine.setTopology(cfg.topology);
    engine.setHostBpm(cfg.hostBpm);

    for (int d = 0; d < 2; ++d)
    {
        engine.deck(d).fx().setFadeFxArmed(cfg.fadeFxArmed);
        engine.deck(d).fx().setFadeFxPreset(cfg.fadeFxPreset);
    }
}

} // namespace miniscratch
