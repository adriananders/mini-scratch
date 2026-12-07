// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dsp/VinylPhysicsEngine.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace miniscratch;

TEST_CASE("VinylPhysicsEngine motor start, brake, and SC500 sticker-drift clamp", "[vinyl]")
{
    VinylPhysicsEngine vp;
    vp.prepare(48000.0);

    // 1. Motor starts smoothly toward +1.0
    vp.setMotorRunning(true, false);
    for (int i = 0; i < 48000; ++i)
        (void) vp.processSample();
    REQUIRE(vp.getCurrentVelocity() == Catch::Approx(1.0).margin(0.01));

    // 2. Touching platter without movement clamps velocity cleanly to 0.0 (zero sticker drift!)
    vp.setTouched(true);
    for (int i = 0; i < 4800; ++i) // 100 ms motionless hand
        (void) vp.processSample();
    REQUIRE(vp.getCurrentVelocity() == Catch::Approx(0.0).margin(1e-4));

    // 3. Forward scratch ticks produce positive velocity; reverse ticks produce negative velocity
    for (int ms = 0; ms < 40; ++ms)
    {
        vp.addRelativeTicks(2.0);
        for (int s = 0; s < 48; ++s)
            (void) vp.processSample();
    }
    REQUIRE(vp.getCurrentVelocity() > 0.5);

    for (int ms = 0; ms < 60; ++ms)
    {
        vp.addRelativeTicks(-3.0);
        for (int s = 0; s < 48; ++s)
            (void) vp.processSample();
    }
    REQUIRE(vp.getCurrentVelocity() < -0.5);

    // 4. Releasing platter recovers back to motor speed smoothly
    vp.setTouched(false);
    for (int i = 0; i < 48000; ++i)
        (void) vp.processSample();
    REQUIRE(vp.getCurrentVelocity() == Catch::Approx(1.0).margin(0.02));
}

TEST_CASE("VinylPhysicsEngine anchored phase wraps across 0/1 revolution boundary cleanly", "[vinyl]")
{
    VinylPhysicsEngine vp;
    vp.prepare(48000.0);
    vp.setTouched(true);

    // Cross from 0.98 -> 0.02 forward (should register +0.04 rev forward, NOT -0.96 backward!)
    vp.setAnchoredPhase(0.98, true);
    for (int step = 0; step < 30; ++step)
    {
        const double ph = std::fmod(0.98 + static_cast<double>(step + 1) * 0.01, 1.0);
        vp.setAnchoredPhase(ph, false);
        for (int s = 0; s < 48; ++s)
            (void) vp.processSample();
    }
    REQUIRE(vp.getCurrentVelocity() > 0.2);
}
