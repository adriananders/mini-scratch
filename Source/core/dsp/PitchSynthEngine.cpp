// SPDX-License-Identifier: GPL-3.0-or-later
#include "PitchSynthEngine.h"

#include <algorithm>
#include <cmath>

namespace miniscratch
{

void PitchSynthEngine::reset() noexcept
{
    active_ = false;
    activeSemitone_ = 0;
    octaveOffset_ = 0;
}

void PitchSynthEngine::setScalePreset(ScalePreset preset) noexcept
{
    scale_ = preset;
    switch (preset)
    {
        case ScalePreset::MinorPentatonic: padIntervals_ = { 0, 3, 5, 7 }; break;
        case ScalePreset::MajorTriad:      padIntervals_ = { 0, 4, 7, 12 }; break;
        case ScalePreset::Dorian:          padIntervals_ = { 0, 2, 3, 7 }; break;
        case ScalePreset::Chromatic4:      padIntervals_ = { 0, 1, 2, 3 }; break;
    }
}

void PitchSynthEngine::shiftOctave(int deltaOctaves) noexcept
{
    octaveOffset_ = std::clamp(octaveOffset_ + deltaOctaves, -2, 2);
}

int PitchSynthEngine::getPadSemitone(int padIndex) const noexcept
{
    if (padIndex < 0 || padIndex >= 4)
        return 0;
    return padIntervals_[static_cast<size_t>(padIndex)] + octaveOffset_ * 12;
}

void PitchSynthEngine::triggerPad(int padIndex, bool active) noexcept
{
    if (padIndex < 0 || padIndex >= 4)
        return;

    if (active)
    {
        active_ = true;
        activeSemitone_ = getPadSemitone(padIndex);
    }
    else if (activeSemitone_ == getPadSemitone(padIndex))
    {
        active_ = false;
        activeSemitone_ = 0;
    }
}

void PitchSynthEngine::triggerSemitone(int semitoneOffset, bool active) noexcept
{
    const int clamped = std::clamp(semitoneOffset, -24, 24);
    if (active)
    {
        active_ = true;
        activeSemitone_ = clamped;
    }
    else if (activeSemitone_ == clamped)
    {
        active_ = false;
        activeSemitone_ = 0;
    }
}

double PitchSynthEngine::getPitchRatio() const noexcept
{
    if (! active_ && activeSemitone_ == 0)
        return 1.0;
    return std::pow(2.0, static_cast<double>(activeSemitone_) / 12.0);
}

} // namespace miniscratch
