// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../core/controller/ControlEvent.h"
#include "BattleLookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <functional>

namespace miniscratch
{

// Photorealistic 60fps Serato x djay Pro Virtual Vinyl Platter:
// - Rotating Technics SL-1200 machined strobe dots around the aluminum bezel
// - Serato outer track-position progress arc + capacitive touch neon halo
// - Realistic vinyl micro-grooves + anisotropic glossy vinyl light sheen
// - High-visibility rotating cue sticker, brushed spindle, and live BPM/speed telemetry
class VinylPlatterComponent : public juce::Component
{
public:
    VinylPlatterComponent(int deckIndex, juce::Colour accent)
        : deckIndex_(deckIndex), accent_(accent)
    {
    }

    std::function<void(const ControlEvent&)> onControlEvent;

    void setVisualState(double angleRad,
                        bool touched,
                        bool playing,
                        double velocity,
                        double playheadNorm = 0.0,
                        double effectiveBpm = 92.0) noexcept
    {
        angleRad_ = angleRad;
        touched_ = touched;
        playing_ = playing;
        velocity_ = velocity;
        playheadNorm_ = playheadNorm;
        effectiveBpm_ = effectiveBpm;
    }

    void paint(juce::Graphics& g) override
    {
        constexpr float kPi = 3.14159265358979323846f;
        constexpr float kTwoPi = 6.28318530717958647692f;

        const auto bounds = getLocalBounds().toFloat().reduced(5.0f);
        const float diam = std::min(bounds.getWidth(), bounds.getHeight());
        if (diam < 24.0f)
            return;

        const auto disc = juce::Rectangle<float>(diam, diam).withCentre(bounds.getCentre());
        const auto centre = disc.getCentre();
        const float r = diam * 0.5f;

        // 1. Capacitive Touch Neon Halo / Motor Running Aura
        if (touched_ || playing_)
        {
            const auto auraCol = touched_ ? accent_ : accent_.withAlpha(0.45f);
            g.setColour(auraCol.withAlpha(touched_ ? 0.24f : 0.10f));
            g.drawEllipse(disc.expanded(2.5f), touched_ ? 7.0f : 4.0f);
        }

        // 2. Machined Aluminum Outer Platter Rim (Technics / Pioneer platter bevel)
        juce::ColourGradient bezelGrad(juce::Colour(0xff2c3547), centre.x, disc.getY(),
                                       juce::Colour(0xff0b0e15), centre.x, disc.getBottom(), false);
        g.setGradientFill(bezelGrad);
        g.fillEllipse(disc);

        // 3. Serato Outer Track Progress Ring
        const float progR = r - 2.2f;
        juce::Path bgTrack;
        bgTrack.addCentredArc(centre.x, centre.y, progR, progR, 0.0f, 0.0f, kTwoPi, true);
        g.setColour(juce::Colour(0xff141a26));
        g.strokePath(bgTrack, juce::PathStrokeType(2.4f));

        const float sweep = static_cast<float>(std::clamp(playheadNorm_, 0.0, 1.0)) * kTwoPi;
        if (sweep > 0.01f)
        {
            juce::Path progArc;
            progArc.addCentredArc(centre.x, centre.y, progR, progR, 0.0f, 0.0f, sweep, true);
            g.setColour(touched_ ? BattlePalette::kText0 : accent_);
            g.strokePath(progArc, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));
        }

        // 4. Rotating Technics SL-1200 Strobe Dots along the Platter Rim!
        const float strobeR = r - 6.8f;
        constexpr int kNumDots = 36;
        g.setColour(touched_ ? accent_.brighter(0.3f) : juce::Colour(0xff7e8ca6).withAlpha(0.65f));
        for (int i = 0; i < kNumDots; ++i)
        {
            const float a = static_cast<float>(angleRad_) + (static_cast<float>(i) / static_cast<float>(kNumDots)) * kTwoPi;
            const float dx = centre.x + std::cos(a) * strobeR;
            const float dy = centre.y + std::sin(a) * strobeR;
            const float dotR = (i % 3 == 0) ? 1.65f : 1.05f;
            g.fillEllipse(dx - dotR, dy - dotR, dotR * 2.0f, dotR * 2.0f);
        }

        // 5. Deep Obsidian Vinyl Body + Micro-Grooves + djay Pro Anisotropic Gloss Sheen
        const float vinylR = std::max(8.0f, r - 11.5f);
        const auto vinylRect = juce::Rectangle<float>(vinylR * 2.0f, vinylR * 2.0f).withCentre(centre);

        juce::ColourGradient vinylGrad(juce::Colour(0xff151a24), centre.x, centre.y,
                                       juce::Colour(0xff06080c), centre.x + vinylR, centre.y + vinylR, true);
        g.setGradientFill(vinylGrad);
        g.fillEllipse(vinylRect);

        // Dual anisotropic diagonal vinyl light sheen bands (fixed studio overhead light!)
        {
            juce::Graphics::ScopedSaveState clipState(g);
            juce::Path vinylClip;
            vinylClip.addEllipse(vinylRect);
            g.reduceClipRegion(vinylClip);

            for (float baseAngle : { -0.65f, kPi - 0.65f })
            {
                juce::Path cone;
                cone.startNewSubPath(centre);
                cone.lineTo(centre.x + std::cos(baseAngle - 0.28f) * vinylR * 1.15f,
                            centre.y + std::sin(baseAngle - 0.28f) * vinylR * 1.15f);
                cone.lineTo(centre.x + std::cos(baseAngle + 0.28f) * vinylR * 1.15f,
                            centre.y + std::sin(baseAngle + 0.28f) * vinylR * 1.15f);
                cone.closeSubPath();
                g.setColour(juce::Colours::white.withAlpha(0.045f));
                g.fillPath(cone);
            }
        }

        // Fine concentric vinyl record grooves
        for (int i = 0; i < 9; ++i)
        {
            const float frac = 0.94f - static_cast<float>(i) * 0.068f;
            const float gr = vinylR * frac;
            g.setColour(juce::Colours::white.withAlpha((i % 3 == 0) ? 0.075f : 0.032f));
            g.drawEllipse(centre.x - gr, centre.y - gr, gr * 2.0f, gr * 2.0f, 0.85f);
        }

        // 6. Rotating Cue Sticker & Center Label Ring
        const float labelR = vinylR * 0.38f;
        {
            juce::Graphics::ScopedSaveState rotState(g);
            g.addTransform(juce::AffineTransform::rotation(static_cast<float>(angleRad_), centre.x, centre.y));

            // Glowing High-Visibility Battle Cue Sticker (12 o'clock reference)
            const float stickerW = std::max(5.0f, vinylR * 0.085f);
            const float stickerLen = vinylR * 0.56f;
            g.setColour(accent_.withAlpha(0.32f));
            g.fillRoundedRectangle(centre.x - stickerW * 0.85f, centre.y - vinylR * 0.96f,
                                   stickerW * 1.7f, stickerLen, stickerW * 0.6f);
            g.setColour(BattlePalette::kText0);
            g.fillRoundedRectangle(centre.x - stickerW * 0.45f, centre.y - vinylR * 0.95f,
                                   stickerW * 0.9f, stickerLen, stickerW * 0.4f);

            // Secondary subtle 6 o'clock balance tick on label edge
            g.setColour(accent_.withAlpha(0.75f));
            g.fillRoundedRectangle(centre.x - 1.5f, centre.y + labelR * 0.72f, 3.0f, labelR * 0.26f, 1.5f);
        }

        // 7. Center Anodized Record Label (non-rotating crisp HUD readout!)
        juce::ColourGradient labelGrad(accent_.withAlpha(0.28f).overlaidWith(juce::Colour(0xff141925)),
                                       centre.x, centre.y - labelR,
                                       juce::Colour(0xff090c12),
                                       centre.x, centre.y + labelR, false);
        g.setGradientFill(labelGrad);
        g.fillEllipse(centre.x - labelR, centre.y - labelR, labelR * 2.0f, labelR * 2.0f);

        g.setColour(touched_ ? BattlePalette::kText0 : accent_.withAlpha(0.88f));
        g.drawEllipse(centre.x - labelR, centre.y - labelR, labelR * 2.0f, labelR * 2.0f, 1.6f);

        // Center HUD telemetry (Deck tag + Speed/BPM)
        const auto labelBox = juce::Rectangle<float>(labelR * 1.75f, labelR * 1.55f).withCentre(centre);
        g.setColour(touched_ ? BattlePalette::kText0 : accent_);
        g.setFont(juce::FontOptions(std::clamp(labelR * 0.34f, 8.5f, 12.0f), juce::Font::bold));
        g.drawText(deckIndex_ == 0 ? "DECK 1" : "DECK 2",
                   labelBox.toNearestInt().removeFromTop(static_cast<int>(labelR * 0.55f)),
                   juce::Justification::centred);

        const juce::String hudStr = touched_
                                        ? "SCRATCH"
                                        : (playing_ ? (juce::String(velocity_, 2) + "x")
                                                    : (juce::String(effectiveBpm_, 0) + " BPM"));
        g.setColour(touched_ ? BattlePalette::kEmerald : (playing_ ? BattlePalette::kText0 : BattlePalette::kText1));
        g.setFont(juce::FontOptions(std::clamp(labelR * 0.32f, 8.5f, 11.5f), juce::Font::bold));
        g.drawText(hudStr,
                   labelBox.toNearestInt().removeFromBottom(static_cast<int>(labelR * 0.55f)),
                   juce::Justification::centred);

        // Brushed Metallic Center Spindle Pin
        const float spinR = std::max(3.8f, labelR * 0.14f);
        juce::ColourGradient spinGrad(juce::Colour(0xfff0f5fc), centre.x - spinR * 0.4f, centre.y - spinR * 0.4f,
                                      juce::Colour(0xff525f76), centre.x + spinR, centre.y + spinR, false);
        g.setGradientFill(spinGrad);
        g.fillEllipse(centre.x - spinR, centre.y - spinR, spinR * 2.0f, spinR * 2.0f);

        // 8. Static 12 o'clock Precision Cue Reference Needle
        juce::Path needle;
        needle.addTriangle(centre.x, disc.getY() - 2.0f,
                           centre.x - 5.5f, disc.getY() + 7.5f,
                           centre.x + 5.5f, disc.getY() + 7.5f);
        g.setColour(touched_ ? BattlePalette::kEmerald : BattlePalette::kMagenta);
        g.fillPath(needle);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        dragging_ = true;
        lastPointerAngle_ = pointerAngle(e.position);
        emitTouch(true);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (! dragging_)
            return;

        const double curAngle = pointerAngle(e.position);
        double deltaRad = curAngle - lastPointerAngle_;
        constexpr double kPi = 3.14159265358979323846;
        if (deltaRad > kPi)
            deltaRad -= 2.0 * kPi;
        else if (deltaRad < -kPi)
            deltaRad += 2.0 * kPi;
        lastPointerAngle_ = curAngle;

        const double ticks = (deltaRad / (2.0 * kPi)) * 256.0;
        const int intTicks = static_cast<int>(std::lround(ticks));
        if (intTicks != 0 && onControlEvent)
        {
            ControlEvent evt {};
            evt.deck = static_cast<uint8_t>(deckIndex_);
            evt.id = ControlId::JogDeltaTicks;
            evt.intValue = intTicks;
            onControlEvent(evt);
        }
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (dragging_)
        {
            dragging_ = false;
            emitTouch(false);
        }
    }

private:
    [[nodiscard]] double pointerAngle(juce::Point<float> p) const noexcept
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        return std::atan2(static_cast<double>(p.y - c.y), static_cast<double>(p.x - c.x));
    }

    void emitTouch(bool down) const
    {
        if (onControlEvent)
        {
            ControlEvent evt {};
            evt.deck = static_cast<uint8_t>(deckIndex_);
            evt.id = ControlId::JogTouch;
            evt.intValue = down ? 1 : 0;
            onControlEvent(evt);
        }
    }

    int deckIndex_ { 0 };
    juce::Colour accent_;
    double angleRad_ { 0.0 };
    double velocity_ { 0.0 };
    double playheadNorm_ { 0.0 };
    double effectiveBpm_ { 92.0 };
    bool touched_ { false };
    bool playing_ { false };
    bool dragging_ { false };
    double lastPointerAngle_ { 0.0 };
};

} // namespace miniscratch
