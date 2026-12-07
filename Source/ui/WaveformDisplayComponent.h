// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../core/controller/ControlEvent.h"
#include "../core/io/SampleCache.h"
#include "BattleLookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <functional>
#include <memory>

namespace miniscratch
{

// Serato-Style 3-Band RGB Frequency-Colored Waveform Overview:
// - Bass / Kick  -> Rich Crimson Red
// - Mid / Vocals -> Warm Gold / Emerald
// - Highs / Hats -> Electric Ice-Blue
// Plus beat-grid ticks, glowing single-pad slice-loop bracket overlay, C1-C4 cue flags,
// and click/drag needle-drop scrubbing.
class WaveformDisplayComponent : public juce::Component
{
public:
    WaveformDisplayComponent(int deckIndex, juce::Colour accent)
        : deckIndex_(deckIndex), accent_(accent)
    {
    }

    std::function<void(const ControlEvent&)> onControlEvent;

    void setVisualState(std::shared_ptr<const LoadedSample> sample,
                        double playheadNorm,
                        const std::array<double, 4>& hotCues,
                        bool loopActive = false,
                        double loopStartNorm = 0.0,
                        double loopEndNorm = 0.0)
    {
        sample_ = std::move(sample);
        playheadNorm_ = playheadNorm;
        hotCues_ = hotCues;
        loopActive_ = loopActive;
        loopStartNorm_ = loopStartNorm;
        loopEndNorm_ = loopEndNorm;
    }

    static juce::Colour seratoRgbForEnergy(float hiRatio) noexcept
    {
        const float h = std::clamp(hiRatio, 0.0f, 1.0f);
        if (h < 0.35f)
            return BattlePalette::kBassRed.interpolatedWith(BattlePalette::kMidGold, h / 0.35f);
        if (h < 0.68f)
            return BattlePalette::kMidGold.interpolatedWith(BattlePalette::kEmerald, (h - 0.35f) / 0.33f);
        return BattlePalette::kEmerald.interpolatedWith(BattlePalette::kHighIce, (h - 0.68f) / 0.32f);
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        // Deep recessed Serato waveform bay
        juce::ColourGradient bgGrad(juce::Colour(0xff05070b), bounds.getTopLeft(),
                                    juce::Colour(0xff0b0f18), bounds.getBottomLeft(), false);
        g.setGradientFill(bgGrad);
        g.fillRoundedRectangle(bounds, 7.0f);

        // Subtle glass top highlight
        g.setColour(juce::Colours::white.withAlpha(0.03f));
        g.fillRoundedRectangle(bounds.withHeight(bounds.getHeight() * 0.45f), 7.0f);

        const auto inner = bounds.reduced(6.0f, 7.0f);
        const float midY = inner.getCentreY();
        const float halfH = inner.getHeight() * 0.46f;

        // Subtle Serato beat-grid guide lines (16 beats / 4 bars)
        for (int b = 1; b < 16; ++b)
        {
            const float gx = inner.getX() + (static_cast<float>(b) / 16.0f) * inner.getWidth();
            const bool isBar = (b % 4 == 0);
            g.setColour(juce::Colours::white.withAlpha(isBar ? 0.11f : 0.04f));
            g.drawVerticalLine(static_cast<int>(gx), inner.getY(), inner.getBottom());
        }
        g.setColour(juce::Colours::white.withAlpha(0.09f));
        g.drawHorizontalLine(static_cast<int>(midY), inner.getX(), inner.getRight());

        // Played progress tint (subtle Mixxx / djay played-region shading)
        const float px = inner.getX() + static_cast<float>(std::clamp(playheadNorm_, 0.0, 1.0)) * inner.getWidth();
        if (px > inner.getX() + 1.0f)
        {
            g.setColour(accent_.withAlpha(0.07f));
            g.fillRect(inner.getX(), inner.getY(), px - inner.getX(), inner.getHeight());
        }

        // 3-Band Serato RGB Frequency-Colored Waveform Bars
        if (sample_ != nullptr)
        {
            const float binW = inner.getWidth() / static_cast<float>(LoadedSample::kOverviewBins);
            const float barW = std::max(1.3f, binW - 0.45f);
            for (size_t i = 0; i < LoadedSample::kOverviewBins; ++i)
            {
                const float amp = sample_->peakAmp[i];
                if (amp < 0.002f)
                    continue;
                const float h = std::max(2.0f, amp * halfH);
                const float x = inner.getX() + static_cast<float>(i) * binW;
                const auto col = seratoRgbForEnergy(sample_->highEnergy[i]);

                // Outer translucent body + crisp bright inner core (Serato HD look)
                g.setColour(col.withAlpha(0.75f));
                g.fillRect(x, midY - h, barW, h * 2.0f);
                g.setColour(col.brighter(0.35f).withAlpha(0.90f));
                g.fillRect(x, midY - h * 0.48f, barW, h * 0.96f);
            }
        }

        // Active Loop / Single-Pad Slice Loop Region with Glowing Brackets
        if (loopActive_ && loopEndNorm_ > loopStartNorm_ + 1e-4)
        {
            const float lx0 = inner.getX() + static_cast<float>(std::clamp(loopStartNorm_, 0.0, 1.0)) * inner.getWidth();
            const float lx1 = inner.getX() + static_cast<float>(std::clamp(loopEndNorm_, 0.0, 1.0)) * inner.getWidth();
            const float lw = std::max(3.0f, lx1 - lx0);
            g.setColour(BattlePalette::kEmerald.withAlpha(0.16f));
            g.fillRect(lx0, inner.getY(), lw, inner.getHeight());
            g.setColour(BattlePalette::kEmerald);
            g.fillRect(lx0, inner.getY(), lw, 2.2f);
            g.fillRect(lx0, inner.getBottom() - 2.2f, lw, 2.2f);
            g.drawVerticalLine(static_cast<int>(lx0), inner.getY(), inner.getBottom());
            g.drawVerticalLine(static_cast<int>(lx1), inner.getY(), inner.getBottom());
        }

        // Hot Cue Flags (C1..C4)
        const std::array<juce::Colour, 4> cueCols {
            BattlePalette::kDeck1, BattlePalette::kAmber, BattlePalette::kEmerald, BattlePalette::kMagenta
        };
        for (size_t c = 0; c < 4; ++c)
        {
            if (hotCues_[c] < 0.0)
                continue;
            const float cx = inner.getX() + static_cast<float>(hotCues_[c]) * inner.getWidth();
            g.setColour(cueCols[c].withAlpha(0.85f));
            g.drawVerticalLine(static_cast<int>(cx), inner.getY(), inner.getBottom());
            g.fillRoundedRectangle(cx - 7.0f, inner.getY() - 2.5f, 14.0f, 11.5f, 3.0f);
            g.setColour(juce::Colours::black);
            g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
            g.drawText(juce::String(static_cast<int>(c) + 1),
                       static_cast<int>(cx - 7.0f), static_cast<int>(inner.getY() - 2.5f), 14, 11,
                       juce::Justification::centred);
        }

        // Glowing Serato White Playhead Needle
        g.setColour(juce::Colours::white.withAlpha(0.28f));
        g.fillRect(px - 3.0f, inner.getY() - 1.0f, 6.0f, inner.getHeight() + 2.0f);
        g.setColour(juce::Colours::white);
        g.fillRect(px - 1.1f, inner.getY() - 1.0f, 2.2f, inner.getHeight() + 2.0f);

        // Outer beveled border
        g.setColour(BattlePalette::kLine);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 7.0f, 1.0f);
    }

    void mouseDown(const juce::MouseEvent& e) override { scrubTo(e.position.x); }
    void mouseDrag(const juce::MouseEvent& e) override { scrubTo(e.position.x); }

private:
    void scrubTo(float x) const
    {
        if (! onControlEvent)
            return;
        const float norm = std::clamp((x - 6.0f) / std::max(1.0f, static_cast<float>(getWidth() - 12)), 0.0f, 1.0f);
        ControlEvent evt {};
        evt.deck = static_cast<uint8_t>(deckIndex_);
        evt.id = ControlId::GrooveAnchorSync;
        evt.floatValue = norm;
        onControlEvent(evt);
    }

    int deckIndex_ { 0 };
    juce::Colour accent_;
    std::shared_ptr<const LoadedSample> sample_;
    double playheadNorm_ { 0.0 };
    std::array<double, 4> hotCues_ { -1.0, -1.0, -1.0, -1.0 };
    bool loopActive_ { false };
    double loopStartNorm_ { 0.0 };
    double loopEndNorm_ { 0.0 };
};

} // namespace miniscratch
