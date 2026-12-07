// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace miniscratch
{

// Pitch Fader operating mode:
// - Percent: classic DJ turntable/battle percentage ranges (±6% .. ±100%)
// - Octave:  musical turntablist exponential octave ranges (±1 .. ±6 octaves)
enum class PitchMode : uint8_t
{
    Percent = 0,
    Octave = 1
};

// Musical scale / chord tuning presets for fretted "Pitch Snap" in Octave Mode.
// Every preset includes pitch-class 0 (root) so center detent (0.0) always snaps to exact unity (0 st).
enum class PitchScale : uint8_t
{
    Chromatic = 0,
    Major,
    Minor,
    Dorian,
    Mixolydian,
    Phrygian,
    Blues,
    MinorPentatonic,
    MajorPentatonic,
    HarmonicMinor,
    MajorChord,
    MinorChord,
    Major7Chord,
    Minor7Chord,
    Dominant7Chord,
    PowerFifths
};

// Zero-allocation, real-time-safe musical pitch quantizer for turntablist octave pitch-fader routines.
class PitchQuantizer
{
public:
    static constexpr int kNumScales = 16;

    static constexpr std::array<const char*, kNumScales> kScaleNames {
        "Chromatic",
        "Major",
        "Minor",
        "Dorian",
        "Mixolydian",
        "Phrygian",
        "Blues",
        "Min Pentatonic",
        "Maj Pentatonic",
        "Harmonic Minor",
        "Major Chord",
        "Minor Chord",
        "Maj7 Chord",
        "Min7 Chord",
        "Dom7 Chord",
        "Power / 5ths"
    };

    // 12-bit pitch-class mask (bit 0 = root C, bit 1 = C#, ..., bit 11 = B)
    [[nodiscard]] static constexpr uint16_t getScaleMask(PitchScale scale) noexcept
    {
        switch (scale)
        {
            case PitchScale::Chromatic:       return 0b111111111111u; // 0,1,2,3,4,5,6,7,8,9,10,11
            case PitchScale::Major:           return 0b101010110101u; // 0,2,4,5,7,9,11
            case PitchScale::Minor:           return 0b010110101101u; // 0,2,3,5,7,8,10
            case PitchScale::Dorian:          return 0b011010101101u; // 0,2,3,5,7,9,10
            case PitchScale::Mixolydian:      return 0b011010110101u; // 0,2,4,5,7,9,10
            case PitchScale::Phrygian:        return 0b010110101011u; // 0,1,3,5,7,8,10
            case PitchScale::Blues:           return 0b010011101001u; // 0,3,5,6,7,10
            case PitchScale::MinorPentatonic: return 0b010010101001u; // 0,3,5,7,10
            case PitchScale::MajorPentatonic: return 0b001010010101u; // 0,2,4,7,9
            case PitchScale::HarmonicMinor:   return 0b100110101101u; // 0,2,3,5,7,8,11
            case PitchScale::MajorChord:      return 0b000010010001u; // 0,4,7
            case PitchScale::MinorChord:      return 0b000010001001u; // 0,3,7
            case PitchScale::Major7Chord:     return 0b100010010001u; // 0,4,7,11
            case PitchScale::Minor7Chord:     return 0b010010001001u; // 0,3,7,10
            case PitchScale::Dominant7Chord:  return 0b010010010001u; // 0,4,7,10
            case PitchScale::PowerFifths:     return 0b000010000001u; // 0,7
        }
        return 0b111111111111u;
    }

    [[nodiscard]] static constexpr bool isSemitoneInScale(int semitone, PitchScale scale) noexcept
    {
        int pc = semitone % 12;
        if (pc < 0)
            pc += 12;
        return (getScaleMask(scale) & static_cast<uint16_t>(1u << static_cast<unsigned>(pc))) != 0u;
    }

    // Snap continuous `rawSemitones` onto the nearest allowed semitone in `scale` within [-maxSemitones, +maxSemitones],
    // using tiny Schmitt-trigger hysteresis around `prevSnapped` to prevent 1-LSB hardware fader chatter at fret borders.
    [[nodiscard]] static int snapSemitone(double rawSemitones,
                                          int maxSemitones,
                                          PitchScale scale,
                                          int prevSnapped = 0,
                                          bool hasPrev = false,
                                          double hysteresis = 0.12) noexcept
    {
        const int bound = std::max(1, maxSemitones);
        const double clamped = std::clamp(rawSemitones, -static_cast<double>(bound), static_cast<double>(bound));
        const int center = static_cast<int>(std::lround(clamped));
        const int lo = std::max(-bound, center - 12);
        const int hi = std::min(bound, center + 12);

        int bestNote = 0;
        double bestDist = 1e9;
        for (int candidate = lo; candidate <= hi; ++candidate)
        {
            if (! isSemitoneInScale(candidate, scale))
                continue;

            const double dist = std::abs(static_cast<double>(candidate) - clamped);
            if (dist < bestDist - 1e-9 || (std::abs(dist - bestDist) <= 1e-9 && std::abs(candidate) < std::abs(bestNote)))
            {
                bestDist = dist;
                bestNote = candidate;
            }
        }

        if (hasPrev && prevSnapped >= -bound && prevSnapped <= bound && isSemitoneInScale(prevSnapped, scale))
        {
            const double prevDist = std::abs(static_cast<double>(prevSnapped) - clamped);
            if (prevDist <= bestDist + hysteresis)
                return prevSnapped;
        }

        return bestNote;
    }

    [[nodiscard]] static double semitonesToRatio(double semitones) noexcept
    {
        return std::pow(2.0, std::clamp(semitones, -72.0, 72.0) / 12.0);
    }
};

} // namespace miniscratch
