// SPDX-License-Identifier: GPL-3.0-or-later
#include "SampleCache.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace miniscratch
{

namespace
{
constexpr double kTwoPi = 6.28318530717958647692;
} // namespace

SampleCache::SampleCache()
{
    formatManager_.registerBasicFormats();
}

void SampleCache::computeOverview(LoadedSample& sample)
{
    sample.peakAmp.fill(0.0f);
    sample.lowEnergy.fill(0.0f);
    sample.highEnergy.fill(0.0f);

    if (sample.numSamples <= 0 || sample.master.getNumChannels() <= 0)
        return;

    const float* chL = sample.master.getReadPointer(0);
    const float* chR = sample.master.getNumChannels() > 1 ? sample.master.getReadPointer(1) : chL;
    const int binSize = std::max(1, sample.numSamples / static_cast<int>(LoadedSample::kOverviewBins));

    for (size_t b = 0; b < LoadedSample::kOverviewBins; ++b)
    {
        const int start = static_cast<int>(b) * binSize;
        const int end = std::min(sample.numSamples, start + binSize);
        float peak = 0.0f;
        float lp = 0.0f;
        float lowSum = 0.0f;
        float highSum = 0.0f;
        int count = 0;

        for (int i = start; i < end; ++i)
        {
            const float mono = 0.5f * (chL[i] + chR[i]);
            peak = std::max(peak, std::abs(mono));
            lp += 0.06f * (mono - lp);
            const float hp = mono - lp;
            lowSum += std::abs(lp);
            highSum += std::abs(hp);
            ++count;
        }

        sample.peakAmp[b] = std::clamp(peak, 0.0f, 1.0f);
        if (count > 0)
        {
            sample.lowEnergy[b] = std::clamp((lowSum / static_cast<float>(count)) * 3.0f, 0.0f, 1.0f);
            sample.highEnergy[b] = std::clamp((highSum / static_cast<float>(count)) * 3.0f, 0.0f, 1.0f);
        }
    }
}

std::shared_ptr<const LoadedSample> SampleCache::loadFromFile(const juce::File& fileOrDir)
{
    if (! fileOrDir.exists())
        return nullptr;

    // Check for 4-WAV stem pack directory (e.g., MyTrack.stems/{vocals,drums,bass,other}.wav)
    if (fileOrDir.isDirectory())
    {
        const std::array<const char*, 4> stemNames { "vocals", "drums", "bass", "other" };
        const std::array<const char*, 4> altNames { "vocal", "drum", "sub", "melody" };

        auto result = std::make_shared<LoadedSample>();
        result->name = fileOrDir.getFileNameWithoutExtension();
        result->sourceFile = fileOrDir;

        int maxSamples = 0;
        double rate = 48000.0;
        int loadedCount = 0;

        for (size_t s = 0; s < 4; ++s)
        {
            juce::File f = fileOrDir.getChildFile(juce::String(stemNames[s]) + ".wav");
            if (! f.existsAsFile())
                f = fileOrDir.getChildFile(juce::String(altNames[s]) + ".wav");
            if (! f.existsAsFile())
                continue;

            std::unique_ptr<juce::AudioFormatReader> reader(formatManager_.createReaderFor(f));
            if (reader == nullptr || reader->lengthInSamples <= 0)
                continue;

            const int len = static_cast<int>(std::min<juce::int64>(reader->lengthInSamples, 48000LL * 600LL));
            rate = reader->sampleRate;
            result->stems[s].setSize(2, len, false, true, false);
            reader->read(&result->stems[s], 0, len, 0, true, true);
            if (reader->numChannels == 1)
                result->stems[s].copyFrom(1, 0, result->stems[s], 0, 0, len);

            maxSamples = std::max(maxSamples, len);
            ++loadedCount;
        }

        if (loadedCount == 0 || maxSamples == 0)
            return nullptr;

        result->sampleRate = rate;
        result->numSamples = maxSamples;
        result->hasFourStems = true;
        result->master.setSize(2, maxSamples, false, true, false);
        for (size_t s = 0; s < 4; ++s)
        {
            if (result->stems[s].getNumSamples() < maxSamples)
                result->stems[s].setSize(2, maxSamples, true, true, false);
            result->master.addFrom(0, 0, result->stems[s], 0, 0, maxSamples);
            result->master.addFrom(1, 0, result->stems[s], 1, 0, maxSamples);
        }

        computeOverview(*result);
        return result;
    }

    // Standard single audio file (WAV / AIFF / MP3 / FLAC / OGG)
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager_.createReaderFor(fileOrDir));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return nullptr;

    auto result = std::make_shared<LoadedSample>();
    result->name = fileOrDir.getFileName();
    result->sourceFile = fileOrDir;
    result->sampleRate = reader->sampleRate;
    result->numSamples = static_cast<int>(std::min<juce::int64>(reader->lengthInSamples, 48000LL * 600LL));
    result->master.setSize(2, result->numSamples, false, true, false);

    reader->read(&result->master, 0, result->numSamples, 0, true, true);
    if (reader->numChannels == 1)
        result->master.copyFrom(1, 0, result->master, 0, 0, result->numSamples);

    computeOverview(*result);
    return result;
}

std::shared_ptr<const LoadedSample> SampleCache::createStarterScratchSentence(double sampleRate)
{
    // 4-second skipless scratch battle sentence with 4 classic cues:
    // C1 (0.00): "AAAHH" harmonic formant stab
    // C2 (0.25): "FRRRESH" crisp transient + sweep
    // C3 (0.50): "BEEP" classic 1 kHz turntablist tone
    // C4 (0.75): "YEEAAH" rich saw-formant glide
    auto s = std::make_shared<LoadedSample>();
    s->name = "SKIPLESS_AHH_FRESH_STARTER.wav";
    s->sampleRate = sampleRate;
    s->bpm = 100.0;
    s->numSamples = static_cast<int>(sampleRate * 4.0);
    s->master.setSize(2, s->numSamples, false, true, false);
    s->defaultHotCues = { 0.0, 0.25, 0.50, 0.75 };

    float* L = s->master.getWritePointer(0);
    float* R = s->master.getWritePointer(1);

    uint32_t rng = 0xCAFEBABEu;
    auto nextNoise = [&]() noexcept -> float {
        rng ^= rng << 13u;
        rng ^= rng >> 17u;
        rng ^= rng << 5u;
        return (static_cast<float>(rng & 0xFFFFu) / 32768.0f) - 1.0f;
    };

    const int segLen = s->numSamples / 4;
    for (int i = 0; i < s->numSamples; ++i)
    {
        const int seg = std::min(3, i / segLen);
        const double localT = static_cast<double>(i - seg * segLen) / sampleRate;
        const double segDur = static_cast<double>(segLen) / sampleRate;
        const double envAttack = std::min(1.0, localT / 0.012);
        const double envDecay = std::exp(-localT * 2.4);
        const double envEnd = std::clamp((segDur - localT) / 0.03, 0.0, 1.0);
        const double env = envAttack * envEnd;
        float val = 0.0f;

        if (seg == 0)
        {
            // "AAAHH" warm vocal-like harmonic stack (F0=155Hz, F1=720Hz, F2=1240Hz)
            const double f0 = 155.0 + 18.0 * std::sin(kTwoPi * 4.5 * localT);
            double sig = 0.0;
            for (int h = 1; h <= 9; ++h)
            {
                const double freq = f0 * h;
                const double d1 = (freq - 720.0) / 180.0;
                const double d2 = (freq - 1240.0) / 260.0;
                const double formant = std::exp(-0.5 * d1 * d1) + 0.65 * std::exp(-0.5 * d2 * d2);
                sig += std::sin(kTwoPi * freq * localT) * (0.18 + formant) / static_cast<double>(h);
            }
            val = static_cast<float>(std::tanh(sig * 1.4) * env * (0.35 + 0.65 * envDecay) * 0.72);
        }
        else if (seg == 1)
        {
            // "FRRRESH" consonant burst + snappy formant punch
            const double burst = std::exp(-localT * 18.0);
            const double f0 = 210.0 - 45.0 * std::min(1.0, localT * 2.0);
            const double body = std::sin(kTwoPi * f0 * localT)
                                + 0.6 * std::sin(kTwoPi * f0 * 2.0 * localT)
                                + 0.45 * std::sin(kTwoPi * f0 * 3.0 * localT)
                                + 0.3 * std::sin(kTwoPi * f0 * 5.0 * localT);
            val = static_cast<float>((nextNoise() * burst * 0.55 + std::tanh(body) * envDecay * 0.65) * env);
        }
        else if (seg == 2)
        {
            // Classic 1000 Hz + 2000 Hz scratch tone ("BEEP") for clean tone-play / Pitch Synth
            const double tone = std::sin(kTwoPi * 523.25 * localT) * 0.55
                                + std::sin(kTwoPi * 1046.5 * localT) * 0.32
                                + std::sin(kTwoPi * 1569.75 * localT) * 0.14;
            val = static_cast<float>(tone * env * 0.7);
        }
        else
        {
            // "YEEAAH" rich upward-glide vocal chord
            const double f0 = 130.81 * (1.0 + 0.25 * std::min(1.0, localT * 3.0));
            const double saw = std::sin(kTwoPi * f0 * localT)
                               + 0.5 * std::sin(kTwoPi * f0 * 2.0 * localT)
                               + 0.4 * std::sin(kTwoPi * f0 * 3.0 * localT)
                               + 0.35 * std::sin(kTwoPi * f0 * 4.0 * localT)
                               + 0.25 * std::sin(kTwoPi * f0 * 6.0 * localT);
            val = static_cast<float>(std::tanh(saw * 0.9) * env * (0.4 + 0.6 * envDecay) * 0.72);
        }

        L[i] = val;
        R[i] = val;
    }

    computeOverview(*s);
    return s;
}

std::shared_ptr<const LoadedSample> SampleCache::createStarterBoomBapLooper(double sampleRate, double bpm)
{
    // 2-bar (8-beat) portablism looper beat with TRUE 4-stem separation!
    // Stem 0 = Vocals (chant), Stem 1 = Drums (kick/snare/hat), Stem 2 = Bass (808/sub), Stem 3 = Melody (rhodes chord)
    auto s = std::make_shared<LoadedSample>();
    s->name = "PORTABLIST_LOOPER_92BPM.stems";
    s->sampleRate = sampleRate;
    s->bpm = bpm;

    const double beatSec = 60.0 / bpm;
    const double totalSec = beatSec * 8.0; // 2 bars
    s->numSamples = static_cast<int>(std::round(totalSec * sampleRate));
    s->hasFourStems = true;
    s->master.setSize(2, s->numSamples, false, true, false);
    for (auto& st : s->stems)
        st.setSize(2, s->numSamples, false, true, false);

    uint32_t rng = 0x12345678u;
    auto nextNoise = [&]() noexcept -> float {
        rng ^= rng << 13u;
        rng ^= rng >> 17u;
        rng ^= rng << 5u;
        return (static_cast<float>(rng & 0xFFFFu) / 32768.0f) - 1.0f;
    };

    float* vocL = s->stems[0].getWritePointer(0);
    float* vocR = s->stems[0].getWritePointer(1);
    float* drmL = s->stems[1].getWritePointer(0);
    float* drmR = s->stems[1].getWritePointer(1);
    float* basL = s->stems[2].getWritePointer(0);
    float* basR = s->stems[2].getWritePointer(1);
    float* melL = s->stems[3].getWritePointer(0);
    float* melR = s->stems[3].getWritePointer(1);

    // Classic boom-bap 16th-note step pattern (32 steps = 2 bars)
    const double stepSec = beatSec * 0.25;

    for (int i = 0; i < s->numSamples; ++i)
    {
        const double t = static_cast<double>(i) / sampleRate;
        const int step = static_cast<int>(t / stepSec) % 32;
        const double st = std::fmod(t, stepSec);

        // --- Stem 1: Drums (Kick, Snare, Closed Hat) ---
        float drum = 0.0f;
        const bool isKick = (step == 0 || step == 7 || step == 10 || step == 16 || step == 23 || step == 26);
        const bool isSnare = (step == 4 || step == 12 || step == 20 || step == 28);
        const bool isHat = (step % 2 == 0);

        if (isKick)
        {
            const double kFreq = 46.0 + 135.0 * std::exp(-st * 38.0);
            const double kEnv = std::exp(-st * 11.0);
            drum += static_cast<float>(std::sin(kTwoPi * kFreq * st) * kEnv * 0.72);
        }
        if (isSnare)
        {
            const double sEnv = std::exp(-st * 18.0);
            const double body = std::sin(kTwoPi * 195.0 * st) * std::exp(-st * 28.0);
            drum += static_cast<float>((nextNoise() * 0.45 + body * 0.42) * sEnv * 0.62);
        }
        if (isHat)
        {
            const double hEnv = std::exp(-st * 62.0);
            drum += static_cast<float>(nextNoise() * hEnv * 0.14);
        }
        drmL[i] = drum;
        drmR[i] = drum;

        // --- Stem 2: Sub Bass (C1 -> G1 -> Bb1 -> F1 groove) ---
        const double bassFreq = (step < 8) ? 65.41 : (step < 16 ? 58.27 : (step < 24 ? 51.91 : 49.00));
        const double bEnv = std::min(1.0, st / 0.01) * std::exp(-st * 2.2);
        const float bass = static_cast<float>(std::sin(kTwoPi * bassFreq * t) * 0.34 * (0.55 + 0.45 * bEnv));
        basL[i] = bass;
        basR[i] = bass;

        // --- Stem 3: Dusty Stereo Minor-7th Rhodes Stab ---
        const double chordT = std::fmod(t, beatSec * 4.0);
        const double cEnv = std::min(1.0, chordT / 0.015) * std::exp(-chordT * 1.4);
        const double cL = std::sin(kTwoPi * 261.63 * t) + 0.75 * std::sin(kTwoPi * 311.13 * t)
                          + 0.65 * std::sin(kTwoPi * 392.00 * t) + 0.5 * std::sin(kTwoPi * 466.16 * t);
        const double cR = std::sin(kTwoPi * 262.10 * t) + 0.75 * std::sin(kTwoPi * 310.70 * t)
                          + 0.65 * std::sin(kTwoPi * 392.60 * t) + 0.5 * std::sin(kTwoPi * 465.50 * t);
        melL[i] = static_cast<float>(cL * cEnv * 0.12);
        melR[i] = static_cast<float>(cR * cEnv * 0.12);

        // --- Stem 0: Subtle Rhythm Vocal Chant on beats 1 & 5 ---
        float voc = 0.0f;
        if (step == 0 || step == 16)
        {
            const double vEnv = std::min(1.0, st / 0.008) * std::exp(-st * 9.0);
            voc = static_cast<float>((std::sin(kTwoPi * 330.0 * st) * 0.5
                                      + std::sin(kTwoPi * 660.0 * st) * 0.35
                                      + std::sin(kTwoPi * 990.0 * st) * 0.25)
                                     * vEnv * 0.22);
        }
        vocL[i] = voc;
        vocR[i] = voc;

        s->master.setSample(0, i, std::clamp(vocL[i] + drmL[i] + basL[i] + melL[i], -0.98f, 0.98f));
        s->master.setSample(1, i, std::clamp(vocR[i] + drmR[i] + basR[i] + melR[i], -0.98f, 0.98f));
    }

    computeOverview(*s);
    return s;
}

} // namespace miniscratch
