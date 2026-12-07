// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>

namespace miniscratch
{

// Pro DJ Battle Console Palette — inspired by Serato DJ Pro, Algoriddim djay Pro, and Mixxx LateNight
namespace BattlePalette
{
inline const juce::Colour kBg0       { 0xff06080c }; // Obsidian chassis
inline const juce::Colour kBg1       { 0xff111621 }; // Brushed anodized charcoal top
inline const juce::Colour kBg1Bot    { 0xff0a0d14 }; // Brushed anodized charcoal bottom
inline const juce::Colour kBg2       { 0xff182030 }; // Machined button / control well
inline const juce::Colour kLine      { 0xff263044 }; // Hairline metallic bevel
inline const juce::Colour kSpec      { 0x1effffff }; // 1px top specular highlight
inline const juce::Colour kText0     { 0xfff5f8fd }; // Crisp pure white
inline const juce::Colour kText1     { 0xffa8b5ca }; // Cool brushed silver
inline const juce::Colour kText2     { 0xff69778f }; // Recessed silkscreen grey
inline const juce::Colour kDeck1     { 0xff1ea7ff }; // Serato Electric Deck 1 Blue
inline const juce::Colour kDeck2     { 0xffff6e1a }; // Serato Battle Deck 2 Amber-Orange
inline const juce::Colour kAmber     { 0xffff6e1a }; // Battle Amber
inline const juce::Colour kCyan      { 0xff00e5ff }; // djay Electric Cyan
inline const juce::Colour kEmerald   { 0xff20f08b }; // Serato Play / Loop / Quartz LED Green
inline const juce::Colour kMagenta   { 0xffff2e55 }; // Serato Cue / Rec / Peak Crimson
inline const juce::Colour kBassRed   { 0xffff3848 }; // Serato 3-Band Bass Crimson
inline const juce::Colour kMidGold   { 0xffffb82e }; // Serato 3-Band Mid Gold
inline const juce::Colour kHighIce   { 0xff54d6ff }; // Serato 3-Band High Ice-Blue
} // namespace BattlePalette

class BattleLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BattleLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, BattlePalette::kBg0);
        setColour(juce::TextButton::buttonColourId, BattlePalette::kBg2);
        setColour(juce::TextButton::buttonOnColourId, BattlePalette::kDeck1.withAlpha(0.28f));
        setColour(juce::TextButton::textColourOffId, BattlePalette::kText1);
        setColour(juce::TextButton::textColourOnId, BattlePalette::kText0);
        setColour(juce::Slider::trackColourId, BattlePalette::kDeck1);
        setColour(juce::Slider::backgroundColourId, juce::Colour(0xff0d121b));
        setColour(juce::Slider::thumbColourId, juce::Colour(0xffe8eef7));
        setColour(juce::Slider::textBoxTextColourId, BattlePalette::kText1);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff0a0e16));
        setColour(juce::Slider::textBoxOutlineColourId, BattlePalette::kLine.withAlpha(0.75f));
        setColour(juce::Label::textColourId, BattlePalette::kText0);
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff131926));
        setColour(juce::ComboBox::outlineColourId, BattlePalette::kLine);
        setColour(juce::ComboBox::textColourId, BattlePalette::kText0);
        setColour(juce::ComboBox::arrowColourId, BattlePalette::kDeck1);
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff0e131e));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, BattlePalette::kDeck1.withAlpha(0.30f));
        setColour(juce::PopupMenu::textColourId, BattlePalette::kText0);
        setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff0c1018));
        setColour(juce::TextEditor::outlineColourId, BattlePalette::kLine);
        setColour(juce::TextEditor::focusedOutlineColourId, BattlePalette::kDeck1);
        setColour(juce::TextEditor::textColourId, BattlePalette::kText0);
    }

    static void drawAnodizedPanel(juce::Graphics& g,
                                  juce::Rectangle<float> bounds,
                                  float cornerRadius,
                                  juce::Colour borderTint)
    {
        // Deep subtle vertical metallic chassis gradient
        juce::ColourGradient grad(BattlePalette::kBg1, bounds.getTopLeft(),
                                  BattlePalette::kBg1Bot, bounds.getBottomLeft(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, cornerRadius);

        // Subtle 1px top specular metallic bevel
        g.setColour(BattlePalette::kSpec);
        g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f),
                             bounds.getX() + cornerRadius,
                             bounds.getRight() - cornerRadius);

        // Crisp edge border
        g.setColour(borderTint);
        g.drawRoundedRectangle(bounds.reduced(0.5f), cornerRadius, 1.15f);
    }

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& /*bgColour*/,
                              bool highlighted,
                              bool down) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
        const bool enabled = button.isEnabled();
        const bool toggled = enabled && button.getToggleState();
        const bool isPad = static_cast<bool>(button.getProperties().getWithDefault("pad", false));
        const bool isTransport = static_cast<bool>(button.getProperties().getWithDefault("transport", false));

        juce::Colour accent = BattlePalette::kDeck1;
        if (button.getProperties().contains("accent"))
            accent = juce::Colour::fromString(button.getProperties()["accent"].toString());

        if (isPad)
        {
            drawPadButton(g, bounds, accent, enabled, toggled, highlighted, down);
            return;
        }

        drawHardwareButton(g, bounds, accent, isTransport, enabled, toggled, highlighted, down);
    }

    void drawButtonText(juce::Graphics& g,
                        juce::TextButton& button,
                        bool /*highlighted*/,
                        bool /*down*/) override
    {
        const bool isPad = static_cast<bool>(button.getProperties().getWithDefault("pad", false));
        const bool isTransport = static_cast<bool>(button.getProperties().getWithDefault("transport", false));
        const float fontSize = isPad ? 10.5f : std::clamp(static_cast<float>(button.getHeight()) * 0.44f, 9.5f, 12.0f);
        g.setFont(juce::FontOptions(fontSize, juce::Font::bold));

        const bool toggled = button.isEnabled() && button.getToggleState();
        auto col = toggled ? BattlePalette::kText0 : BattlePalette::kText1;
        if (! button.isEnabled())
            col = BattlePalette::kText2.withAlpha(0.45f);
        g.setColour(col);

        auto textBounds = button.getLocalBounds().reduced(isTransport ? 12 : 4, 2);
        if (isPad)
            textBounds.removeFromBottom(4);
        g.drawFittedText(button.getButtonText(), textBounds, juce::Justification::centred, 2, 0.85f);
    }

    void drawComboBox(juce::Graphics& g,
                      int width,
                      int height,
                      bool isButtonDown,
                      int /*buttonX*/,
                      int /*buttonY*/,
                      int /*buttonW*/,
                      int /*buttonH*/,
                      juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<int>(0, 0, width, height).toFloat().reduced(0.5f);
        const bool enabled = box.isEnabled();
        juce::ColourGradient grad(isButtonDown ? juce::Colour(0xff1e2739) : juce::Colour(0xff161d2c),
                                  bounds.getTopLeft(),
                                  juce::Colour(0xff0d111a),
                                  bounds.getBottomLeft(),
                                  false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 5.0f);

        g.setColour(enabled ? BattlePalette::kLine.brighter(0.15f) : BattlePalette::kLine.withAlpha(0.35f));
        g.drawRoundedRectangle(bounds, 5.0f, 1.0f);

        // Crisp downward chevron arrow
        const float ax = static_cast<float>(width) - 12.0f;
        const float ay = static_cast<float>(height) * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath(ax - 3.5f, ay - 1.8f);
        arrow.lineTo(ax, ay + 2.2f);
        arrow.lineTo(ax + 3.5f, ay - 1.8f);
        g.setColour(enabled ? box.findColour(juce::ComboBox::arrowColourId) : BattlePalette::kText2.withAlpha(0.4f));
        g.strokePath(arrow, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawRotarySlider(juce::Graphics& g,
                          int x,
                          int y,
                          int width,
                          int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        // Pioneer DJM / djay Pro Machined Hardware Rotary Knob with Glowing LED Collar
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(2.5f);
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        const auto accent = slider.findColour(juce::Slider::trackColourId);
        const bool isBipolar = static_cast<bool>(slider.getProperties().getWithDefault("bipolar", false));
        const float arcRadius = radius - 2.0f;

        // Subtle outer dial ticks + 12 o'clock center detent marker
        const float midAngle = 0.5f * (rotaryStartAngle + rotaryEndAngle);
        if (isBipolar)
        {
            g.setColour(BattlePalette::kText1.withAlpha(0.65f));
            g.fillEllipse(centre.x - 1.3f, centre.y - radius - 1.2f, 2.6f, 2.6f);
        }

        // Recessed background LED track
        juce::Path bgArc;
        bgArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                            rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(juce::Colour(0xff1b2333));
        g.strokePath(bgArc, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Glowing active value collar (outer bloom + sharp core)
        const float originAngle = isBipolar ? midAngle : rotaryStartAngle;
        if (std::abs(angle - originAngle) > 0.02f)
        {
            juce::Path valArc;
            valArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                 std::min(originAngle, angle), std::max(originAngle, angle), true);
            g.setColour(accent.withAlpha(0.28f));
            g.strokePath(valArc, juce::PathStrokeType(5.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(accent);
            g.strokePath(valArc, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Drop shadow + anodized metallic knob skirt
        const float knobR = std::max(6.0f, radius - 5.2f);
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillEllipse(centre.x - knobR, centre.y - knobR + 2.0f, knobR * 2.0f, knobR * 2.0f);

        juce::ColourGradient capGrad(juce::Colour(0xff2c364b), centre.x - knobR * 0.4f, centre.y - knobR,
                                     juce::Colour(0xff0d111a), centre.x + knobR * 0.4f, centre.y + knobR, false);
        g.setGradientFill(capGrad);
        g.fillEllipse(centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);

        // Knurled inner cap ring
        const float innerR = knobR * 0.78f;
        g.setColour(juce::Colour(0xff141a26));
        g.fillEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f);
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.drawEllipse(centre.x - knobR + 0.6f, centre.y - knobR + 0.6f,
                      (knobR - 0.6f) * 2.0f, (knobR - 0.6f) * 2.0f, 1.0f);

        // Crisp illuminated indicator pointer
        juce::Path ptr;
        ptr.addRoundedRectangle(-1.5f, -(knobR - 1.5f), 3.0f, knobR * 0.56f, 1.4f);
        const bool nearCenter = isBipolar && std::abs(sliderPosProportional - 0.5f) < 0.02f;
        g.setColour(nearCenter ? BattlePalette::kText0 : accent);
        g.fillPath(ptr, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
    }

    void drawLinearSlider(juce::Graphics& g,
                          int x,
                          int y,
                          int width,
                          int height,
                          float sliderPos,
                          float minSliderPos,
                          float maxSliderPos,
                          juce::Slider::SliderStyle style,
                          juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
        const auto accent = slider.findColour(juce::Slider::trackColourId);

        if (static_cast<bool>(slider.getProperties().getWithDefault("bipolarPitch", false))
            && style == juce::Slider::LinearVertical)
        {
            drawVerticalPitchFader(g, bounds, sliderPos, accent, slider);
            return;
        }

        if (static_cast<bool>(slider.getProperties().getWithDefault("crossfader", false))
            && style == juce::Slider::LinearHorizontal)
        {
            drawBattleCrossfader(g, bounds, sliderPos);
            return;
        }

        if (style == juce::Slider::LinearHorizontal)
        {
            drawHorizontalMixerSlider(g, bounds, sliderPos, accent);
            return;
        }

        juce::LookAndFeel_V4::drawLinearSlider(g, x, y, width, height,
                                               sliderPos, minSliderPos, maxSliderPos, style, slider);
    }

private:
    static void drawPadButton(juce::Graphics& g,
                              juce::Rectangle<float> bounds,
                              juce::Colour accent,
                              bool enabled,
                              bool toggled,
                              bool highlighted,
                              bool down)
    {
        // Serato / MPC Illuminated Rubber Performance Pad
        const float radius = 6.0f;
        const auto baseTop = toggled ? accent.withAlpha(0.32f) : juce::Colour(0xff19202e);
        const auto baseBot = toggled ? accent.withAlpha(0.14f) : juce::Colour(0xff0f141e);
        const auto litTop = down ? baseTop.brighter(0.25f) : (highlighted ? baseTop.brighter(0.1f) : baseTop);
        juce::ColourGradient padGrad(litTop, bounds.getTopLeft(), baseBot, bounds.getBottomLeft(), false);
        g.setGradientFill(padGrad);
        g.fillRoundedRectangle(bounds, radius);

        g.setColour(juce::Colours::white.withAlpha(toggled ? 0.16f : 0.06f));
        g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.5f),
                             bounds.getX() + 6.0f, bounds.getRight() - 6.0f);

        // Signature glowing bottom LED light-bar
        const auto barRect = juce::Rectangle<float>(bounds.getX() + 6.0f, bounds.getBottom() - 5.0f,
                                                    std::max(8.0f, bounds.getWidth() - 12.0f), 3.2f);
        if (toggled || down)
        {
            g.setColour(accent.withAlpha(0.35f));
            g.fillRoundedRectangle(barRect.expanded(2.0f, 1.5f), 2.5f);
        }
        g.setColour(enabled ? (toggled || down ? accent : accent.withAlpha(0.55f)) : BattlePalette::kLine);
        g.fillRoundedRectangle(barRect, 1.6f);

        g.setColour(enabled ? (toggled ? accent : BattlePalette::kLine.brighter(0.15f))
                            : BattlePalette::kLine.withAlpha(0.35f));
        g.drawRoundedRectangle(bounds, radius, toggled ? 1.5f : 1.0f);
    }

    static void drawHardwareButton(juce::Graphics& g,
                                   juce::Rectangle<float> bounds,
                                   juce::Colour accent,
                                   bool isTransport,
                                   bool enabled,
                                   bool toggled,
                                   bool highlighted,
                                   bool down)
    {
        const float radius = isTransport ? 7.0f : 5.5f;
        juce::Colour topCol = toggled ? accent.withAlpha(0.34f) : juce::Colour(0xff1a2232);
        juce::Colour botCol = toggled ? accent.withAlpha(0.16f) : juce::Colour(0xff101520);
        if (enabled && down)
        {
            topCol = topCol.brighter(0.22f);
            botCol = botCol.brighter(0.15f);
        }
        else if (enabled && highlighted)
        {
            topCol = topCol.brighter(0.10f);
        }
        else if (! enabled)
        {
            topCol = topCol.withAlpha(0.35f);
            botCol = botCol.withAlpha(0.35f);
        }

        juce::ColourGradient grad(topCol, bounds.getTopLeft(), botCol, bounds.getBottomLeft(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, radius);

        if (enabled && ! down)
        {
            g.setColour(juce::Colours::white.withAlpha(toggled ? 0.18f : 0.07f));
            g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f),
                                 bounds.getX() + radius, bounds.getRight() - radius);
        }

        if (toggled)
        {
            g.setColour(accent.withAlpha(0.28f));
            g.drawRoundedRectangle(bounds.expanded(0.8f), radius + 0.5f, 2.2f);
        }

        const auto borderCol = ! enabled ? BattlePalette::kLine.withAlpha(0.30f)
                                         : (toggled ? accent : (isTransport ? accent.withAlpha(0.45f)
                                                                            : BattlePalette::kLine.brighter(0.15f)));
        g.setColour(borderCol);
        g.drawRoundedRectangle(bounds, radius, toggled ? 1.4f : 1.0f);

        if (isTransport && enabled)
        {
            const float pipR = 2.6f;
            const float px = bounds.getX() + 7.5f;
            const float py = bounds.getCentreY();
            if (toggled)
            {
                g.setColour(accent.withAlpha(0.4f));
                g.fillEllipse(px - pipR * 1.9f, py - pipR * 1.9f, pipR * 3.8f, pipR * 3.8f);
            }
            g.setColour(toggled ? accent : accent.withAlpha(0.32f));
            g.fillEllipse(px - pipR, py - pipR, pipR * 2.0f, pipR * 2.0f);
        }
    }

    static void drawVerticalPitchFader(juce::Graphics& g,
                                       juce::Rectangle<float> bounds,
                                       float sliderPos,
                                       juce::Colour accent,
                                       const juce::Slider& slider)
    {
        const float cx = bounds.getCentreX();
        const float trackTop = bounds.getY() + 12.0f;
        const float trackBottom = bounds.getBottom() - 12.0f;
        const float trackMid = 0.5f * (trackTop + trackBottom);
        const float trackSpan = std::max(8.0f, trackBottom - trackTop);
        const float clampedThumbY = std::clamp(sliderPos, trackTop, trackBottom);
        const bool inverted = static_cast<bool>(slider.getProperties().getWithDefault("pitchInverted", false));
        const bool snapped = static_cast<bool>(slider.getProperties().getWithDefault("pitchSnapped", false));
        const int fretOctaves = std::clamp(static_cast<int>(slider.getProperties().getWithDefault("pitchFretOctaves", 0)), 0, 6);
        const bool atZero = std::abs(clampedThumbY - trackMid) < 3.0f;

        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.setColour(inverted ? BattlePalette::kCyan : BattlePalette::kText2);
        g.drawText(inverted ? "+" : "-", static_cast<int>(bounds.getX()), static_cast<int>(bounds.getY()) - 1,
                   static_cast<int>(bounds.getWidth()), 12, juce::Justification::centred);
        g.drawText(inverted ? "-" : "+", static_cast<int>(bounds.getX()), static_cast<int>(bounds.getBottom()) - 11,
                   static_cast<int>(bounds.getWidth()), 12, juce::Justification::centred);

        const int divsPerHalf = (snapped && fretOctaves > 0)
                                    ? ((fretOctaves <= 2) ? (fretOctaves * 12) : fretOctaves)
                                    : 5;
        for (int i = -divsPerHalf; i <= divsPerHalf; ++i)
        {
            if (i == 0)
                continue;
            const float norm = static_cast<float>(i) / static_cast<float>(divsPerHalf);
            const float ty = trackMid + norm * (0.5f * trackSpan);
            const bool majorTick = (snapped && fretOctaves > 0)
                                       ? ((fretOctaves > 2) || (i % 12 == 0))
                                       : (std::abs(i) == 5);
            const float len = majorTick ? 11.0f : 7.0f;
            const auto tickCol = (snapped && fretOctaves > 0)
                                     ? BattlePalette::kEmerald.withAlpha(majorTick ? 0.85f : 0.40f)
                                     : BattlePalette::kLine.brighter(0.25f);
            g.setColour(tickCol);
            g.drawHorizontalLine(static_cast<int>(ty), cx - len, cx - 5.0f);
            g.drawHorizontalLine(static_cast<int>(ty), cx + 5.0f, cx + len);
        }

        // Center Quartz-Lock zero tick + glowing emerald LED when at exact 0%
        g.setColour(atZero ? BattlePalette::kEmerald : BattlePalette::kText2);
        g.drawHorizontalLine(static_cast<int>(trackMid), cx - 14.0f, cx - 5.5f);
        g.drawHorizontalLine(static_cast<int>(trackMid), cx + 5.5f, cx + 14.0f);
        if (atZero)
        {
            g.setColour(BattlePalette::kEmerald.withAlpha(0.35f));
            g.fillEllipse(cx + 12.0f, trackMid - 4.0f, 8.0f, 8.0f);
            g.setColour(BattlePalette::kEmerald);
            g.fillEllipse(cx + 14.0f, trackMid - 2.0f, 4.0f, 4.0f);
        }

        g.setColour(juce::Colour(0xff05070b));
        g.fillRoundedRectangle(cx - 3.0f, trackTop, 6.0f, trackSpan, 3.0f);
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        g.drawRoundedRectangle(cx - 3.0f, trackTop, 6.0f, trackSpan, 3.0f, 0.8f);

        const auto railCol = snapped ? BattlePalette::kEmerald : accent;
        const float fillTop = std::min(trackMid, clampedThumbY);
        const float fillH = std::abs(clampedThumbY - trackMid);
        if (fillH > 1.0f)
        {
            g.setColour(railCol.withAlpha(0.30f));
            g.fillRoundedRectangle(cx - 3.0f, fillTop, 6.0f, fillH, 2.0f);
            g.setColour(railCol);
            g.fillRoundedRectangle(cx - 1.6f, fillTop, 3.2f, fillH, 1.5f);
        }

        const float capW = std::min(26.0f, std::max(16.0f, bounds.getWidth() - 8.0f));
        const juce::Rectangle<float> cap(cx - capW * 0.5f, clampedThumbY - 7.5f, capW, 15.0f);
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillRoundedRectangle(cap.translated(0.0f, 2.0f), 3.5f);
        juce::ColourGradient capGrad(juce::Colour(0xff384359), cap.getTopLeft(),
                                     juce::Colour(0xff141925), cap.getBottomLeft(), false);
        g.setGradientFill(capGrad);
        g.fillRoundedRectangle(cap, 3.5f);
        g.setColour(atZero ? BattlePalette::kEmerald : railCol.withAlpha(0.85f));
        g.drawRoundedRectangle(cap, 3.5f, 1.1f);
        g.setColour(juce::Colours::white);
        g.fillRect(cap.getX() + 3.0f, clampedThumbY - 0.9f, cap.getWidth() - 6.0f, 1.8f);
    }

    static void drawBattleCrossfader(juce::Graphics& g,
                                     juce::Rectangle<float> bounds,
                                     float sliderPos)
    {
        const float cy = bounds.getCentreY();
        const float left = bounds.getX() + 14.0f;
        const float right = bounds.getRight() - 14.0f;
        const float span = std::max(10.0f, right - left);
        const float midX = 0.5f * (left + right);
        const float thumbX = std::clamp(sliderPos, left, right);

        for (int i = -4; i <= 4; ++i)
        {
            const float tx = midX + (static_cast<float>(i) / 4.0f) * (0.5f * span);
            const float h = (i == 0) ? 11.0f : ((std::abs(i) == 4) ? 9.5f : 6.0f);
            g.setColour(i == 0 ? BattlePalette::kText1.withAlpha(0.65f) : BattlePalette::kLine.brighter(0.25f));
            g.drawVerticalLine(static_cast<int>(tx), cy - h, cy - 4.5f);
            g.drawVerticalLine(static_cast<int>(tx), cy + 4.5f, cy + h);
        }

        g.setColour(juce::Colour(0xff04060a));
        g.fillRoundedRectangle(left, cy - 3.5f, span, 7.0f, 3.5f);
        g.setColour(BattlePalette::kDeck1.withAlpha(0.65f));
        g.fillRoundedRectangle(left + 1.0f, cy - 1.5f, std::max(0.0f, thumbX - left - 1.0f), 3.0f, 1.5f);
        g.setColour(BattlePalette::kDeck2.withAlpha(0.65f));
        g.fillRoundedRectangle(thumbX, cy - 1.5f, std::max(0.0f, right - thumbX - 1.0f), 3.0f, 1.5f);

        // Iconic Innofader / DJM-S11 Chunky Battle Crossfader Cap
        const float capH = std::min(26.0f, std::max(16.0f, bounds.getHeight() - 3.0f));
        const juce::Rectangle<float> cap(thumbX - 11.0f, cy - capH * 0.5f, 22.0f, capH);
        g.setColour(juce::Colours::black.withAlpha(0.65f));
        g.fillRoundedRectangle(cap.translated(0.0f, 2.0f), 4.0f);

        juce::ColourGradient capGrad(juce::Colour(0xff3e4a63), cap.getTopLeft(),
                                     juce::Colour(0xff151b27), cap.getBottomLeft(), false);
        g.setGradientFill(capGrad);
        g.fillRoundedRectangle(cap, 4.0f);

        g.setColour(juce::Colour(0xff0b0f17));
        g.fillRect(thumbX - 3.5f, cap.getY() + 2.5f, 7.0f, cap.getHeight() - 5.0f);
        g.setColour(juce::Colours::white);
        g.fillRect(thumbX - 1.1f, cap.getY() + 2.0f, 2.2f, cap.getHeight() - 4.0f);
        g.setColour(BattlePalette::kLine.brighter(0.45f));
        g.drawRoundedRectangle(cap, 4.0f, 1.1f);
    }

    static void drawHorizontalMixerSlider(juce::Graphics& g,
                                          juce::Rectangle<float> bounds,
                                          float sliderPos,
                                          juce::Colour accent)
    {
        const float cy = bounds.getCentreY();
        const float left = bounds.getX() + 6.0f;
        const float right = bounds.getRight() - 6.0f;
        const float span = std::max(6.0f, right - left);
        const float thumbX = std::clamp(sliderPos, left, right);

        g.setColour(juce::Colour(0xff070a10));
        g.fillRoundedRectangle(left, cy - 2.5f, span, 5.0f, 2.5f);
        g.setColour(accent.withAlpha(0.85f));
        g.fillRoundedRectangle(left, cy - 2.5f, std::max(0.0f, thumbX - left), 5.0f, 2.5f);

        const juce::Rectangle<float> thumb(thumbX - 5.0f, cy - 6.5f, 10.0f, 13.0f);
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillRoundedRectangle(thumb.translated(0.0f, 1.2f), 3.0f);
        g.setColour(juce::Colour(0xffd7e1f0));
        g.fillRoundedRectangle(thumb, 3.0f);
        g.setColour(accent);
        g.fillRect(thumbX - 1.0f, thumb.getY() + 2.5f, 2.0f, thumb.getHeight() - 5.0f);
    }
};

} // namespace miniscratch
