// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/controller/ControlEventQueue.h"
#include "core/dsp/ScratchEngine.h"
#include "core/io/ConfigStore.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>

using namespace miniscratch;

TEST_CASE("ControlEventQueue lock-free SPSC preserves FIFO order and handles full overflow safely", "[rt]")
{
    ControlEventQueue<64> q;
    REQUIRE(q.approxSize() == 0);

    int pushed = 0;
    for (int i = 0; i < 100; ++i)
    {
        ControlEvent e {};
        e.id = ControlId::JogDeltaTicks;
        e.intValue = i;
        if (q.push(e))
            ++pushed;
    }

    // Ring buffer of capacity 64 holds 63 items without blocking
    REQUIRE(pushed == 63);

    int popped = 0;
    ControlEvent out {};
    while (q.pop(out))
    {
        REQUIRE(out.intValue == popped);
        ++popped;
    }
    REQUIRE(popped == 63);
    REQUIRE(q.approxSize() == 0);
}

TEST_CASE("ScratchEngine renderBlock stays finite and click-safe under extreme scratch stress", "[rt]")
{
    ScratchEngine engine;
    engine.prepare(48000.0, 256);
    engine.loadDefaultStarterSamples();

    std::array<float, 256> outL {};
    std::array<float, 256> outR {};
    std::array<float, 256> pflL {};
    std::array<float, 256> pflR {};

    for (int block = 0; block < 40; ++block)
    {
        ControlEvent evt {};
        evt.deck = 0;
        evt.id = ControlId::JogTouch;
        evt.intValue = (block % 2 == 0) ? 1 : 0;
        (void) engine.hardwareEventQueue().push(evt);

        ControlEvent spin {};
        spin.deck = 0;
        spin.id = ControlId::JogDeltaTicks;
        spin.intValue = (block % 2 == 0) ? 25 : -30;
        (void) engine.hardwareEventQueue().push(spin);

        engine.renderBlock(outL.data(), outR.data(), 256, nullptr, 0, pflL.data(), pflR.data());

        for (int i = 0; i < 256; ++i)
        {
            REQUIRE(std::isfinite(outL[static_cast<size_t>(i)]));
            REQUIRE(std::isfinite(outR[static_cast<size_t>(i)]));
            REQUIRE(std::isfinite(pflL[static_cast<size_t>(i)]));
            REQUIRE(std::isfinite(pflR[static_cast<size_t>(i)]));
            REQUIRE(std::abs(outL[static_cast<size_t>(i)]) <= 1.001f);
            REQUIRE(std::abs(outR[static_cast<size_t>(i)]) <= 1.001f);
        }
    }
}

TEST_CASE("Freshly launched ScratchEngine starts paused and silent on both decks", "[startup][rt]")
{
    ScratchEngine engine;
    engine.prepare(48000.0, 256);
    engine.loadDefaultStarterSamples();

    REQUIRE_FALSE(engine.deck(0).getUiSnapshot().playing);
    REQUIRE_FALSE(engine.deck(1).getUiSnapshot().playing);

    std::array<float, 256> outL {};
    std::array<float, 256> outR {};
    float peak = 0.0f;
    for (int block = 0; block < 10; ++block)
    {
        engine.renderBlock(outL.data(), outR.data(), 256);
        for (int i = 0; i < 256; ++i)
            peak = std::max(peak, std::max(std::abs(outL[static_cast<size_t>(i)]),
                                           std::abs(outR[static_cast<size_t>(i)])));
    }
    REQUIRE(peak == 0.0f);
}

TEST_CASE("Stopping the platter on a loud waveform peak produces zero abrupt clipping clicks", "[scratch][declick]")
{
    // Build a worst-case 120 Hz full-scale (+0.85) wave so stopping mid-crest exposes any hard gate click
    auto loudWave = std::make_shared<LoadedSample>();
    loudWave->name = "LOUD_TEST_TONE.wav";
    loudWave->sampleRate = 48000.0;
    loudWave->bpm = 100.0;
    loudWave->numSamples = 48000;
    loudWave->master.setSize(2, loudWave->numSamples, false, true, false);
    for (int i = 0; i < loudWave->numSamples; ++i)
    {
        const float v = 0.85f * static_cast<float>(std::sin(2.0 * 3.141592653589793 * 120.0 * i / 48000.0));
        loudWave->master.setSample(0, i, v);
        loudWave->master.setSample(1, i, v);
    }

    ScratchDeck deck;
    deck.prepare(48000.0);
    deck.setSample(loudWave);
    deck.setChannelLevel(1.0f);

    // Scratch forward into the loud wave crest, then abruptly stop moving the hand!
    deck.setJogTouch(true);
    float prevL = 0.0f;
    float maxDeltaDuringStop = 0.0f;
    float finalAmp = 0.0f;

    // 1. Move platter forward at ~2.5x scratch speed for 40 ms so we cross both 1.5x AA taper and 0.0x stop
    for (int ms = 0; ms < 40; ++ms)
    {
        deck.addJogTicks(0.35);
        for (int s = 0; s < 48; ++s)
        {
            float outL = 0.0f, outR = 0.0f;
            deck.processSample(outL, outR);
            prevL = outL;
        }
    }

    // 2. Stop feeding ticks completely for 150 ms (platter decelerates to a dead stop!)
    float maxDeltaInStopZone = 0.0f;
    for (int i = 0; i < 48 * 150; ++i)
    {
        float outL = 0.0f, outR = 0.0f;
        deck.processSample(outL, outR);
        const float delta = std::abs(outL - prevL);
        maxDeltaDuringStop = std::max(maxDeltaDuringStop, delta);
        if (std::abs(deck.vinyl().getCurrentVelocity()) < 0.25)
            maxDeltaInStopZone = std::max(maxDeltaInStopZone, delta);
        prevL = outL;
        finalAmp = std::abs(outL);
    }

    // With continuous AA taper + velocity-proportional motion envelope + DC blocker,
    // both overall deceleration and the critical low-speed stop zone are silky-smooth!
    REQUIRE(maxDeltaDuringStop < 0.045f);
    REQUIRE(maxDeltaInStopZone < 0.015f);
    REQUIRE(finalAmp < 1e-3f);
}

TEST_CASE("ConfigStore round-trips SC500-style miniscratch.json cleanly", "[io]")
{
    AppConfig orig {};
    orig.crossfader.cutInLag = 0.012f;
    orig.crossfader.hamster = true;
    orig.crossfader.mixMode = true;
    orig.crossfader.cutBeat = true;
    orig.crossfader.faderStart = true;
    orig.vinyl.slipmatTightness = 0.92;
    orig.vinyl.jogReverse = true;
    orig.flipMode = true;
    orig.pitchRangePercent = 100.0;

    const auto json = ConfigStore::toJsonString(orig);
    const auto decoded = ConfigStore::fromJsonString(json);

    REQUIRE(decoded.crossfader.cutInLag == Catch::Approx(0.012f).margin(1e-5f));
    REQUIRE(decoded.crossfader.hamster == true);
    REQUIRE(decoded.crossfader.mixMode == true);
    REQUIRE(decoded.crossfader.cutBeat == true);
    REQUIRE(decoded.crossfader.faderStart == true);
    REQUIRE(decoded.vinyl.slipmatTightness == Catch::Approx(0.92).margin(1e-5));
    REQUIRE(decoded.vinyl.jogReverse == true);
    REQUIRE(decoded.flipMode == true);
    REQUIRE(decoded.pitchRangePercent == Catch::Approx(100.0));
}
