// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../core/dsp/BattleCrossfader.h"
#include "../plugin/MiniScratchProcessor.h"
#include "BattleLookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>

namespace miniscratch
{

// Center Battle Mixer (Shared / Main Console Controls ONLY):
// - Dual 16-segment live LED VU Meters + Real-Time Crossfader Curve Oscilloscope
// - MAIN Level, CUE (Headphone PFL) Level & Crossfader CUT-IN Lag sliders
// - SC500 / Shinobi Crossfader & Shared FX toggles (HAMSTER, MIX, FADER ST, FADE FX)
// - Crossfader Endpoint Calibration (CAL L / CAL R) + Innofader Battle Crossfader
class CrossfaderScopeComponent : public juce::Component
{
public:
    explicit CrossfaderScopeComponent(MiniScratchProcessor& processor)
        : proc_(processor),
          xfAttach_(processor.apvts(), "crossfader", xfSlider_),
          mainAttach_(processor.apvts(), "mainLevel", mainSlider_),
          cueAttach_(processor.apvts(), "cueLevel", cueSlider_),
          cutAttach_(processor.apvts(), "cutInLag", cutSlider_),
          hamsterAttach_(processor.apvts(), "hamster", hamsterBtn_),
          mixModeAttach_(processor.apvts(), "mixMode", mixModeBtn_),
          fStartAttach_(processor.apvts(), "faderStart", faderStartBtn_),
          fadeFxAttach_(processor.apvts(), "fadeFxArmed", fadeFxBtn_)
    {
        titleLabel_.setText("MAIN BATTLE MIXER", juce::dontSendNotification);
        titleLabel_.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        titleLabel_.setColour(juce::Label::textColourId, BattlePalette::kText1);
        titleLabel_.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(titleLabel_);

        auto setupSlider = [&](juce::Slider& s, juce::Colour col) {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 46, 18);
            s.setColour(juce::Slider::trackColourId, col);
            addAndMakeVisible(s);
        };

        setupSlider(mainSlider_, BattlePalette::kEmerald);
        setupSlider(cueSlider_, BattlePalette::kCyan);
        cueSlider_.setTooltip("Headphone Cue / PFL output level (synced with hardware CUE LEVEL knob)");
        setupSlider(cutSlider_, BattlePalette::kMagenta);
        cutSlider_.setTooltip("Crossfader cut-in curve: 0.005 (razor battle cut) .. 0.500 (linear crossfade) | Hardware: Shift + Cue knob");

        xfSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
        xfSlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        xfSlider_.setColour(juce::Slider::trackColourId, BattlePalette::kDeck1);
        xfSlider_.getProperties().set("crossfader", true);
        addAndMakeVisible(xfSlider_);

        mainLabel_.setText("MAIN", juce::dontSendNotification);
        mainLabel_.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        mainLabel_.setColour(juce::Label::textColourId, BattlePalette::kEmerald);
        addAndMakeVisible(mainLabel_);

        cueLabel_.setText("CUE", juce::dontSendNotification);
        cueLabel_.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        cueLabel_.setColour(juce::Label::textColourId, BattlePalette::kCyan);
        addAndMakeVisible(cueLabel_);

        cutLabel_.setText("CUT-IN", juce::dontSendNotification);
        cutLabel_.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        cutLabel_.setColour(juce::Label::textColourId, BattlePalette::kText2);
        addAndMakeVisible(cutLabel_);

        auto setupToggle = [&](juce::TextButton& b, const juce::String& text, const juce::String& accentHex) {
            b.setButtonText(text);
            b.setClickingTogglesState(true);
            b.getProperties().set("accent", accentHex);
            addAndMakeVisible(b);
        };

        setupToggle(hamsterBtn_, "HAMSTER", "ffff6e1a");
        hamsterBtn_.setTooltip("Reverse crossfader polarity | Hardware: Shift + Left Headphone (PFL 1)");
        setupToggle(mixModeBtn_, "MIX", "ff20f08b");
        mixModeBtn_.setTooltip("Pure 2-deck DJ crossfade between Deck 1 & Deck 2 | Hardware: Shift + Right Headphone (PFL 2)");
        setupToggle(faderStartBtn_, "FADER ST", "ff20f08b");
        setupToggle(fadeFxBtn_, "FADE FX", "ffff2e55");

        fadePresetBtn_.setButtonText("FX TYPE");
        fadePresetBtn_.getProperties().set("accent", "ff00e5ff");
        fadePresetBtn_.onClick = [this] {
            ControlEvent evt {};
            evt.deck = 0xFFu;
            evt.id = ControlId::FadeFxCyclePreset;
            proc_.pushUiControlEvent(evt);
        };
        addAndMakeVisible(fadePresetBtn_);

        calLeftBtn_.setButtonText("CAL L");
        calLeftBtn_.getProperties().set("accent", "ff1ea7ff");
        calLeftBtn_.onClick = [this] { proc_.calibrateCrossfaderLeft(); };
        addAndMakeVisible(calLeftBtn_);

        calRightBtn_.setButtonText("CAL R");
        calRightBtn_.getProperties().set("accent", "ffff6e1a");
        calRightBtn_.onClick = [this] { proc_.calibrateCrossfaderRight(); };
        addAndMakeVisible(calRightBtn_);
    }

    void paint(juce::Graphics& g) override
    {
        BattleLookAndFeel::drawAnodizedPanel(g, getLocalBounds().toFloat(), 10.0f, BattlePalette::kLine);

        // Draw Live Dual-Channel LED VU Meters flanking the Crossfader Gain Oscilloscope
        if (! scopeBounds_.isEmpty())
        {
            auto meterAndScope = scopeBounds_.toFloat();
            const float vuW = 15.0f;
            const auto vuLeft = meterAndScope.removeFromLeft(vuW);
            meterAndScope.removeFromLeft(6.0f);
            const auto vuRight = meterAndScope.removeFromRight(vuW);
            meterAndScope.removeFromRight(6.0f);

            auto drawLedVu = [&](juce::Rectangle<float> box, float peak01) {
                g.setColour(juce::Colour(0xff05070b));
                g.fillRoundedRectangle(box, 3.5f);
                g.setColour(BattlePalette::kLine.withAlpha(0.75f));
                g.drawRoundedRectangle(box, 3.5f, 0.8f);

                const auto inner = box.reduced(2.5f, 3.0f);
                constexpr int kSegs = 16;
                const float segStep = inner.getHeight() / static_cast<float>(kSegs);
                const float segH = std::max(1.5f, segStep - 1.5f);
                const float level = std::clamp(peak01 * 1.18f, 0.0f, 1.0f);

                for (int i = 0; i < kSegs; ++i)
                {
                    const float frac = static_cast<float>(i + 1) / static_cast<float>(kSegs);
                    const bool lit = (level >= frac - 0.04f);
                    const auto segCol = (i >= 14) ? BattlePalette::kMagenta
                                                  : ((i >= 10) ? BattlePalette::kMidGold : BattlePalette::kEmerald);
                    const float sy = inner.getBottom() - static_cast<float>(i + 1) * segStep + 0.7f;
                    g.setColour(lit ? segCol : segCol.withAlpha(0.12f));
                    g.fillRoundedRectangle(inner.getX(), sy, inner.getWidth(), segH, 1.0f);
                }
            };

            drawLedVu(vuLeft, proc_.engine().deck(0).getUiSnapshot().peakLevel);
            drawLedVu(vuRight, proc_.engine().deck(1).getUiSnapshot().peakLevel);

            const auto sb = meterAndScope;
            juce::ColourGradient scopeBg(juce::Colour(0xff05070b), sb.getTopLeft(),
                                         juce::Colour(0xff0b0f18), sb.getBottomLeft(), false);
            g.setGradientFill(scopeBg);
            g.fillRoundedRectangle(sb, 7.0f);
            g.setColour(BattlePalette::kLine);
            g.drawRoundedRectangle(sb, 7.0f, 1.0f);

            const auto plot = sb.reduced(7.0f, 8.0f);
            g.setColour(juce::Colours::white.withAlpha(0.06f));
            g.drawHorizontalLine(static_cast<int>(plot.getCentreY()), plot.getX(), plot.getRight());
            g.drawVerticalLine(static_cast<int>(plot.getCentreX()), plot.getY(), plot.getBottom());

            const auto& xf = proc_.engine().crossfader();
            juce::Path pathA;
            juce::Path fillA;
            juce::Path pathB;
            juce::Path fillB;
            constexpr int kSteps = 72;
            for (int i = 0; i <= kSteps; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(kSteps);
                float g1 = 1.0f;
                float g2 = 1.0f;
                xf.computeTargetGains(t, g1, g2);
                const float px = plot.getX() + t * plot.getWidth();
                const float py1 = plot.getBottom() - g1 * plot.getHeight();
                const float py2 = plot.getBottom() - g2 * plot.getHeight();
                if (i == 0)
                {
                    pathA.startNewSubPath(px, py1);
                    fillA.startNewSubPath(px, plot.getBottom());
                    fillA.lineTo(px, py1);
                    pathB.startNewSubPath(px, py2);
                    fillB.startNewSubPath(px, plot.getBottom());
                    fillB.lineTo(px, py2);
                }
                else
                {
                    pathA.lineTo(px, py1);
                    fillA.lineTo(px, py1);
                    pathB.lineTo(px, py2);
                    fillB.lineTo(px, py2);
                }
            }
            fillA.lineTo(plot.getRight(), plot.getBottom());
            fillA.closeSubPath();
            fillB.lineTo(plot.getRight(), plot.getBottom());
            fillB.closeSubPath();

            g.setColour(BattlePalette::kDeck1.withAlpha(0.11f));
            g.fillPath(fillA);
            g.setColour(BattlePalette::kDeck2.withAlpha(0.11f));
            g.fillPath(fillB);

            g.setColour(BattlePalette::kDeck2);
            g.strokePath(pathB, juce::PathStrokeType(2.0f));
            g.setColour(BattlePalette::kDeck1);
            g.strokePath(pathA, juce::PathStrokeType(2.2f));

            const float pos = xf.getCalibratedPosition();
            float curG1 = 1.0f;
            float curG2 = 1.0f;
            xf.computeTargetGains(pos, curG1, curG2);
            const float cx = plot.getX() + pos * plot.getWidth();
            g.setColour(juce::Colours::white.withAlpha(0.75f));
            g.drawVerticalLine(static_cast<int>(cx), plot.getY(), plot.getBottom());

            const float y1 = plot.getBottom() - curG1 * plot.getHeight();
            const float y2 = plot.getBottom() - curG2 * plot.getHeight();
            g.setColour(BattlePalette::kDeck1.withAlpha(0.35f));
            g.fillEllipse(cx - 6.0f, y1 - 6.0f, 12.0f, 12.0f);
            g.setColour(BattlePalette::kDeck1);
            g.fillEllipse(cx - 3.5f, y1 - 3.5f, 7.0f, 7.0f);

            g.setColour(BattlePalette::kDeck2.withAlpha(0.35f));
            g.fillEllipse(cx - 6.0f, y2 - 6.0f, 12.0f, 12.0f);
            g.setColour(BattlePalette::kDeck2);
            g.fillEllipse(cx - 3.5f, y2 - 3.5f, 7.0f, 7.0f);

            // Scope mode badges: MIX MODE when pure dual-deck mixing is active, else D1/D2 THRU indicators
            const auto xfCfg = xf.getConfig();
            g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
            if (xfCfg.mixMode)
            {
                g.setColour(BattlePalette::kEmerald);
                g.drawText("MIX MODE", static_cast<int>(plot.getCentreX() - 32), static_cast<int>(plot.getY() + 1),
                           64, 12, juce::Justification::centred);
            }
            else
            {
                if (! xfCfg.deck1UseCrossfader)
                {
                    g.setColour(BattlePalette::kDeck1);
                    g.drawText("D1 THRU", static_cast<int>(plot.getX() + 2), static_cast<int>(plot.getY() + 1),
                               50, 12, juce::Justification::left);
                }
                if (! xfCfg.cutBeat)
                {
                    g.setColour(BattlePalette::kDeck2);
                    g.drawText("D2 THRU", static_cast<int>(plot.getRight() - 52), static_cast<int>(plot.getY() + 1),
                               50, 12, juce::Justification::right);
                }
            }
        }

        // Recessed Battle Crossfader Bay plate around xfSlider_
        const auto xfPlate = xfSlider_.getBounds().toFloat().expanded(2.0f, 2.0f);
        if (! xfPlate.isEmpty())
        {
            g.setColour(juce::Colour(0xff070a10));
            g.fillRoundedRectangle(xfPlate, 7.0f);
            g.setColour(BattlePalette::kLine.withAlpha(0.8f));
            g.drawRoundedRectangle(xfPlate, 7.0f, 0.9f);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(10);
        titleLabel_.setBounds(r.removeFromTop(18));
        r.removeFromTop(6);

        // Pin Battle Crossfader cleanly at bottom
        xfSlider_.setBounds(r.removeFromBottom(std::min(38, std::max(28, r.getHeight() / 8))));
        r.removeFromBottom(10);

        // Shared battle mixer buttons above crossfader
        auto calRow = r.removeFromBottom(24);
        const int thirdW = (calRow.getWidth() - 8) / 3;
        calLeftBtn_.setBounds(calRow.removeFromLeft(thirdW));
        calRow.removeFromLeft(4);
        fadePresetBtn_.setBounds(calRow.removeFromLeft(thirdW));
        calRow.removeFromLeft(4);
        calRightBtn_.setBounds(calRow);
        r.removeFromBottom(6);

        auto toggleRow2 = r.removeFromBottom(26);
        faderStartBtn_.setBounds(toggleRow2.removeFromLeft(toggleRow2.getWidth() / 2 - 2));
        toggleRow2.removeFromLeft(4);
        fadeFxBtn_.setBounds(toggleRow2);
        r.removeFromBottom(6);

        auto toggleRow1 = r.removeFromBottom(26);
        hamsterBtn_.setBounds(toggleRow1.removeFromLeft(toggleRow1.getWidth() / 2 - 2));
        toggleRow1.removeFromLeft(4);
        mixModeBtn_.setBounds(toggleRow1);
        r.removeFromBottom(10);

        // Shared MAIN, CUE & CUT-IN sliders
        auto rowCut = r.removeFromBottom(22);
        cutLabel_.setBounds(rowCut.removeFromLeft(48));
        cutSlider_.setBounds(rowCut);
        r.removeFromBottom(6);

        auto rowCue = r.removeFromBottom(22);
        cueLabel_.setBounds(rowCue.removeFromLeft(48));
        cueSlider_.setBounds(rowCue);
        r.removeFromBottom(6);

        auto rowMain = r.removeFromBottom(22);
        mainLabel_.setBounds(rowMain.removeFromLeft(48));
        mainSlider_.setBounds(rowMain);
        r.removeFromBottom(10);

        // Generous remaining height goes to Dual 16-seg LED VU Meters + Crossfader Curve Oscilloscope!
        scopeBounds_ = r;
    }

private:
    MiniScratchProcessor& proc_;
    juce::Rectangle<int> scopeBounds_;

    juce::Label titleLabel_;
    juce::Label mainLabel_;
    juce::Label cueLabel_;
    juce::Label cutLabel_;
    juce::Slider xfSlider_;
    juce::Slider mainSlider_;
    juce::Slider cueSlider_;
    juce::Slider cutSlider_;

    juce::TextButton hamsterBtn_;
    juce::TextButton mixModeBtn_;
    juce::TextButton faderStartBtn_;
    juce::TextButton fadeFxBtn_;
    juce::TextButton fadePresetBtn_;
    juce::TextButton calLeftBtn_;
    juce::TextButton calRightBtn_;

    juce::AudioProcessorValueTreeState::SliderAttachment xfAttach_;
    juce::AudioProcessorValueTreeState::SliderAttachment mainAttach_;
    juce::AudioProcessorValueTreeState::SliderAttachment cueAttach_;
    juce::AudioProcessorValueTreeState::SliderAttachment cutAttach_;
    juce::AudioProcessorValueTreeState::ButtonAttachment hamsterAttach_;
    juce::AudioProcessorValueTreeState::ButtonAttachment mixModeAttach_;
    juce::AudioProcessorValueTreeState::ButtonAttachment fStartAttach_;
    juce::AudioProcessorValueTreeState::ButtonAttachment fadeFxAttach_;
};

} // namespace miniscratch
