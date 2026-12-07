// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>

namespace miniscratch
{

// Shinobi-inspired Pitch Synth / Tone-Play engine.
// Maps Mixtrack Go Pads 1-4 (or MIDI keyboard notes C3-B4) to instant musical semitone ratios.
class PitchSynthEngine
{
public:
    enum class ScalePreset : uint8_t
    {
        MinorPentatonic = 0, // 0, +3, +5, +7
        MajorTriad = 1,      // 0, +4, +7, +12
        Dorian = 2,          // 0, +2, +3, +7
        Chromatic4 = 3       // 0, +1, +2, +3
    };

    void reset() noexcept;

    void setScalePreset(ScalePreset preset) noexcept;
    [[nodiscard]] ScalePreset getScalePreset() const noexcept { return scale_; }
    void setPadIntervals(const std::array<int, 4>& intervals) noexcept { padIntervals_ = intervals; }

    void shiftOctave(int deltaOctaves) noexcept;
    [[nodiscard]] int getOctaveOffset() const noexcept { return octaveOffset_; }

    // Trigger via hardware Pad 0..3
    void triggerPad(int padIndex, bool active) noexcept;

    // Trigger explicit semitone offset (e.g., from DAW Piano Roll Notes C3..B4)
    void triggerSemitone(int semitoneOffset, bool active) noexcept;

    [[nodiscard]] bool isActive() const noexcept { return active_; }
    [[nodiscard]] int getActiveSemitone() const noexcept { return activeSemitone_; }
    [[nodiscard]] int getPadSemitone(int padIndex) const noexcept;
    [[nodiscard]] double getPitchRatio() const noexcept;

private:
    ScalePreset scale_ { ScalePreset::MinorPentatonic };
    int octaveOffset_ { 0 };
    bool active_ { false };
    int activeSemitone_ { 0 };
    std::array<int, 4> padIntervals_ { 0, 3, 5, 7 };
};

} // namespace miniscratch
