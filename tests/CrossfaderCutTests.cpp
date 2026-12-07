// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dsp/BattleCrossfader.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace miniscratch;

TEST_CASE("BattleCrossfader razor Cut-In, Hamster, Mix Mode, and per-deck XFADE/THRU routing", "[crossfader]")
{
    BattleCrossfader xf;
    xf.prepare(48000.0);

    BattleCrossfader::Config cfg {};
    cfg.curveMode = BattleCrossfader::CurveMode::BattleCut;
    cfg.cutInLag = 0.02f; // 2% InnoFader cut-in
    cfg.calMin = 0.0f;
    cfg.calMax = 1.0f;
    cfg.hamster = false;
    cfg.mixMode = false;
    cfg.deck1UseCrossfader = true;
    cfg.cutBeat = false;
    xf.setConfig(cfg);

    float g1 = 0.0f, g2 = 0.0f;

    // Far right (1.0): Deck 1 fully cut (0.0), Deck 2 open (1.0)
    xf.computeTargetGains(1.0f, g1, g2);
    REQUIRE(g1 == Catch::Approx(0.0f).margin(1e-4f));
    REQUIRE(g2 == Catch::Approx(1.0f).margin(1e-4f));

    // Just 2.5% off far right (0.975): Deck 1 already 100% open!
    xf.computeTargetGains(0.975f, g1, g2);
    REQUIRE(g1 == Catch::Approx(1.0f).margin(1e-4f));

    // Far left (0.0) with Deck 2 THRU: Beat deck (Deck 2) stays 100% continuous!
    xf.computeTargetGains(0.0f, g1, g2);
    REQUIRE(g1 == Catch::Approx(1.0f).margin(1e-4f));
    REQUIRE(g2 == Catch::Approx(1.0f).margin(1e-4f));

    // Route Deck 2 to XFADE: far left now cuts Deck 2 cleanly
    cfg.cutBeat = true;
    xf.setConfig(cfg);
    xf.computeTargetGains(0.0f, g1, g2);
    REQUIRE(g2 == Catch::Approx(0.0f).margin(1e-4f));

    // Enable Mix Mode: pure 2-deck DJ crossfade (Deck 1 Left <-> Deck 2 Right) with equal-power mixing!
    cfg.mixMode = true;
    cfg.cutBeat = false; // Mix mode cleanly crossfades both decks regardless of battle THRU state!
    xf.setConfig(cfg);
    xf.computeTargetGains(0.0f, g1, g2);
    REQUIRE(g1 == Catch::Approx(1.0f).margin(1e-4f));
    REQUIRE(g2 == Catch::Approx(0.0f).margin(1e-4f));
    xf.computeTargetGains(0.5f, g1, g2);
    REQUIRE(g1 == Catch::Approx(0.7071f).margin(1e-3f));
    REQUIRE(g2 == Catch::Approx(0.7071f).margin(1e-3f));
    REQUIRE(g1 * g1 + g2 * g2 == Catch::Approx(1.0f).margin(1e-3f)); // Constant-power mixing!
    xf.computeTargetGains(1.0f, g1, g2);
    REQUIRE(g1 == Catch::Approx(0.0f).margin(1e-4f));
    REQUIRE(g2 == Catch::Approx(1.0f).margin(1e-4f));

    // Mix Mode + Cut-In at 0.50 -> exact pure linear crossfade (g1 = 1 - x, g2 = x)
    cfg.cutInLag = 0.50f;
    xf.setConfig(cfg);
    xf.computeTargetGains(0.5f, g1, g2);
    REQUIRE(g1 == Catch::Approx(0.5f).margin(1e-4f));
    REQUIRE(g2 == Catch::Approx(0.5f).margin(1e-4f));

    // Hamster reverses polarity cleanly in Battle mode
    cfg.mixMode = false;
    cfg.cutInLag = 0.02f;
    cfg.hamster = true;
    xf.setConfig(cfg);
    xf.computeTargetGains(0.0f, g1, g2);
    REQUIRE(g1 == Catch::Approx(0.0f).margin(1e-4f));
    REQUIRE(g2 == Catch::Approx(1.0f).margin(1e-4f));
    xf.computeTargetGains(0.5f, g1, g2);
    REQUIRE(g1 == Catch::Approx(1.0f).margin(1e-4f));

    // Cut-In at max 0.50 -> exact full-travel linear crossfade (g1 = 1 - x, g2 = x) when both decks routed to XFADE
    cfg.hamster = false;
    cfg.cutInLag = 0.50f;
    cfg.deck1UseCrossfader = true;
    cfg.cutBeat = true;
    xf.setConfig(cfg);
    for (float pos : { 0.0f, 0.25f, 0.50f, 0.75f, 1.0f })
    {
        xf.computeTargetGains(pos, g1, g2);
        REQUIRE(g1 == Catch::Approx(1.0f - pos).margin(1e-4f));
        REQUIRE(g2 == Catch::Approx(pos).margin(1e-4f));
    }

    // Per-deck passthrough (THRU): Deck 1 THRU + Deck 2 XFADE -> Deck 1 always 1.0 while Deck 2 fades linearly!
    cfg.deck1UseCrossfader = false;
    cfg.cutBeat = true;
    xf.setConfig(cfg);
    xf.computeTargetGains(0.0f, g1, g2);
    REQUIRE(g1 == Catch::Approx(1.0f).margin(1e-4f));
    REQUIRE(g2 == Catch::Approx(0.0f).margin(1e-4f));
    xf.computeTargetGains(0.5f, g1, g2);
    REQUIRE(g1 == Catch::Approx(1.0f).margin(1e-4f));
    REQUIRE(g2 == Catch::Approx(0.5f).margin(1e-4f));
    xf.computeTargetGains(1.0f, g1, g2);
    REQUIRE(g1 == Catch::Approx(1.0f).margin(1e-4f));
    REQUIRE(g2 == Catch::Approx(1.0f).margin(1e-4f));

    // Both decks THRU -> both always audible (1.0) at any crossfader position
    cfg.deck1UseCrossfader = false;
    cfg.cutBeat = false;
    xf.setConfig(cfg);
    xf.computeTargetGains(0.0f, g1, g2);
    REQUIRE(g1 == Catch::Approx(1.0f).margin(1e-4f));
    REQUIRE(g2 == Catch::Approx(1.0f).margin(1e-4f));
    xf.computeTargetGains(1.0f, g1, g2);
    REQUIRE(g1 == Catch::Approx(1.0f).margin(1e-4f));
    REQUIRE(g2 == Catch::Approx(1.0f).margin(1e-4f));
}

TEST_CASE("BattleCrossfader Shinobi Fader Start triggers once on closed->open edge without clicks", "[crossfader]")
{
    BattleCrossfader xf;
    xf.prepare(48000.0);

    BattleCrossfader::Config cfg {};
    cfg.cutInLag = 0.02f;
    cfg.faderStart = true;
    cfg.declickMs = 2.0f;
    xf.setConfig(cfg);

    // Slam fully closed (right)
    xf.setRawPosition(1.0f);
    for (int i = 0; i < 400; ++i)
        (void) xf.processSample();

    // Open fader -> expect exactly ONE faderStart trigger and smooth de-clicked gain ramp
    xf.setRawPosition(0.5f);
    int triggerCount = 0;
    float prevGain = 0.0f;
    float maxStep = 0.0f;
    for (int i = 0; i < 400; ++i)
    {
        const auto res = xf.processSample();
        if (res.faderStartTriggered)
            ++triggerCount;
        maxStep = std::max(maxStep, std::abs(res.gainDeck1 - prevGain));
        prevGain = res.gainDeck1;
    }

    REQUIRE(triggerCount == 1);
    REQUIRE(prevGain == Catch::Approx(1.0f).margin(0.01f));
    REQUIRE(maxStep < 0.08f); // Verified click-free raised-cosine / exponential ramp
}
