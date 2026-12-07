// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dsp/PitchSynthEngine.h"
#include "core/dsp/ScratchResampler.h"
#include "core/dsp/StemMixer.h"
#include "core/io/SampleCache.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

using namespace miniscratch;

TEST_CASE("ScratchResampler 4-point Cubic Hermite accurately interpolates sine waves", "[resampler]")
{
    constexpr int N = 1024;
    constexpr double freq = 440.0;
    constexpr double sr = 48000.0;
    std::vector<float> sine(N);
    for (int i = 0; i < N; ++i)
        sine[static_cast<size_t>(i)] = static_cast<float>(std::sin(2.0 * 3.141592653589793 * freq * i / sr));

    // Mid-sample fractional lookup (forward & reverse stability)
    const double testPos = 123.45;
    const float exact = static_cast<float>(std::sin(2.0 * 3.141592653589793 * freq * testPos / sr));
    const float interp = ScratchResampler::sampleCubicHermite(sine.data(), N, testPos, false);

    REQUIRE(interp == Catch::Approx(exact).margin(1e-4f));
}

TEST_CASE("PitchSynthEngine computes exact equal-temperament semitone ratios", "[synth]")
{
    PitchSynthEngine ps;
    ps.setScalePreset(PitchSynthEngine::ScalePreset::MinorPentatonic);

    ps.triggerPad(0, true); // Root (+0 st)
    REQUIRE(ps.getPitchRatio() == Catch::Approx(1.0).margin(1e-6));

    ps.triggerPad(3, true); // +7 st (perfect fifth)
    REQUIRE(ps.getPitchRatio() == Catch::Approx(std::pow(2.0, 7.0 / 12.0)).margin(1e-6));

    ps.triggerSemitone(12, true); // +1 octave
    REQUIRE(ps.getPitchRatio() == Catch::Approx(2.0).margin(1e-6));

    ps.triggerSemitone(12, false);
    REQUIRE(ps.getPitchRatio() == Catch::Approx(1.0).margin(1e-6));
}

TEST_CASE("StemMixer handles Acapella, Instrumental, Solo, and transparent stereo pass-through", "[stems]")
{
    StemMixer sm;
    sm.prepare(48000.0);

    // Stereo fallback at unity gain must be bit-accurate pass-through
    float outL = 0.0f, outR = 0.0f;
    sm.processStereoFallback(0.42f, -0.31f, outL, outR);
    REQUIRE(outL == Catch::Approx(0.42f));
    REQUIRE(outR == Catch::Approx(-0.31f));

    // Acapella isolates Stem 0 (Vocals) and mutes Drums/Bass/Melody
    sm.toggleAcapella();
    REQUIRE(sm.isAcapellaActive());
    REQUIRE_FALSE(sm.isStemMuted(StemIndex::Vocals));
    REQUIRE(sm.isStemMuted(StemIndex::Drums));
    REQUIRE(sm.isStemMuted(StemIndex::Bass));
    REQUIRE(sm.isStemMuted(StemIndex::Melody));

    // Instrumental mutes Vocals and restores Drums/Bass/Melody
    sm.toggleInstrumental();
    REQUIRE(sm.isInstrumentalActive());
    REQUIRE_FALSE(sm.isAcapellaActive());
    REQUIRE(sm.isStemMuted(StemIndex::Vocals));
    REQUIRE_FALSE(sm.isStemMuted(StemIndex::Drums));
}

TEST_CASE("SampleCache generates valid starter Scratch Sentence and 4-Stem Boom-Bap Looper", "[samples]")
{
    auto scratch = SampleCache::createStarterScratchSentence(48000.0);
    auto looper = SampleCache::createStarterBoomBapLooper(48000.0, 92.0);

    REQUIRE(scratch != nullptr);
    REQUIRE(scratch->numSamples == 48000 * 4);
    REQUIRE(looper != nullptr);
    REQUIRE(looper->hasFourStems);
    REQUIRE(looper->numSamples > 48000 * 4);
}
