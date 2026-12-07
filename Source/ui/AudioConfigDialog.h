// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../plugin/MiniScratchProcessor.h"
#include "BattleLookAndFeel.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace miniscratch
{

// Standalone Audio Interface & Main / Cue (PFL) Stereo Output Routing panel.
// Lets the user pick an audio device (e.g. 4-ch Numark MixTrack Go Audio), enable all outputs,
// assign separate Main Out and Cue/Headphone Out channel pairs, and test each output independently.
class AudioConfigPanel : public juce::Component,
                         private juce::ChangeListener
{
public:
    AudioConfigPanel(MiniScratchProcessor& processor, juce::AudioDeviceManager& dm)
        : proc_(processor),
          deviceManager_(dm),
          deviceSelector_(dm, 0, 0, 2, 16, false, false, false, false)
    {
        deviceManager_.addChangeListener(this);
        setLookAndFeel(&lookAndFeel_);

        routingTitle_.setText("MAIN & CUE / HEADPHONE OUTPUT ROUTING", juce::dontSendNotification);
        routingTitle_.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        routingTitle_.setColour(juce::Label::textColourId, BattlePalette::kAmber);
        addAndMakeVisible(routingTitle_);

        hintLabel_.setText("Select a 4+ channel interface (e.g. Numark MixTrack Go Audio) for private Cue/PFL & Browse Preview.",
                           juce::dontSendNotification);
        hintLabel_.setFont(juce::FontOptions(10.5f));
        hintLabel_.setColour(juce::Label::textColourId, BattlePalette::kText2);
        addAndMakeVisible(hintLabel_);

        mainOutLabel_.setText("MAIN OUT (PA / SPEAKERS):", juce::dontSendNotification);
        mainOutLabel_.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        mainOutLabel_.setColour(juce::Label::textColourId, BattlePalette::kEmerald);
        addAndMakeVisible(mainOutLabel_);

        cueOutLabel_.setText("CUE / PFL OUT (HEADPHONES):", juce::dontSendNotification);
        cueOutLabel_.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        cueOutLabel_.setColour(juce::Label::textColourId, BattlePalette::kCyan);
        addAndMakeVisible(cueOutLabel_);

        mainOutBox_.onChange = [this] { applyRoutingSelection(); };
        cueOutBox_.onChange = [this] { applyRoutingSelection(); };
        addAndMakeVisible(mainOutBox_);
        addAndMakeVisible(cueOutBox_);

        enableAllOutBtn_.setButtonText("ENABLE ALL OUTPUT CHANNELS");
        enableAllOutBtn_.getProperties().set("accent", "ff10e88a");
        enableAllOutBtn_.onClick = [this] { enableAllDeviceOutputs(); };
        addAndMakeVisible(enableAllOutBtn_);

        testMainBtn_.setButtonText("TEST MAIN");
        testMainBtn_.getProperties().set("accent", "ff10e88a");
        testMainBtn_.onClick = [this] { proc_.engine().triggerMainAudioCue(2, 587.3f); };
        addAndMakeVisible(testMainBtn_);

        testCueBtn_.setButtonText("TEST CUE");
        testCueBtn_.getProperties().set("accent", "ff00e5ff");
        testCueBtn_.onClick = [this] { proc_.engine().triggerPflAudioCue(2, 1046.5f); };
        addAndMakeVisible(testCueBtn_);

        addAndMakeVisible(deviceSelector_);

        // Automatically activate all outputs on multi-channel interfaces so Cue Ch 3-4 works immediately!
        ensureMultiChannelOutputsEnabled();
        refreshChannelPairs();
        setSize(540, 560);
    }

    ~AudioConfigPanel() override
    {
        try
        {
            deviceManager_.removeChangeListener(this);
            setLookAndFeel(nullptr);
            if (StandaloneAudioHost::saveDeviceState != nullptr)
                StandaloneAudioHost::saveDeviceState();
        }
        catch (const std::exception& e)
        {
            juce::Logger::writeToLog(juce::String("[AudioConfigPanel] cleanup error: ") + e.what());
        }
        catch (...)
        {
            juce::Logger::writeToLog("[AudioConfigPanel] unknown cleanup error");
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(BattlePalette::kBg0);
        if (! routingCardBounds_.isEmpty())
        {
            const auto card = routingCardBounds_.toFloat();
            BattleLookAndFeel::drawAnodizedPanel(g, card, 10.0f, BattlePalette::kEmerald.withAlpha(0.42f));
            g.setColour(BattlePalette::kEmerald);
            g.fillRoundedRectangle(card.getX() + 14.0f, card.getY() + 1.0f,
                                   std::max(24.0f, card.getWidth() - 28.0f), 3.0f, 1.5f);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(12);
        routingCardBounds_ = r.removeFromBottom(178);
        r.removeFromBottom(10);
        deviceSelector_.setBounds(r);

        auto card = routingCardBounds_.reduced(12);
        routingTitle_.setBounds(card.removeFromTop(18));
        hintLabel_.setBounds(card.removeFromTop(18));
        card.removeFromTop(6);

        auto rowMain = card.removeFromTop(26);
        mainOutLabel_.setBounds(rowMain.removeFromLeft(195));
        testMainBtn_.setBounds(rowMain.removeFromRight(84));
        rowMain.removeFromLeft(6);
        rowMain.removeFromRight(8);
        mainOutBox_.setBounds(rowMain);
        card.removeFromTop(8);

        auto rowCue = card.removeFromTop(26);
        cueOutLabel_.setBounds(rowCue.removeFromLeft(195));
        testCueBtn_.setBounds(rowCue.removeFromRight(84));
        rowCue.removeFromLeft(6);
        rowCue.removeFromRight(8);
        cueOutBox_.setBounds(rowCue);
        card.removeFromTop(10);

        enableAllOutBtn_.setBounds(card.removeFromTop(26));
    }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override
    {
        if (updatingDevice_)
            return;
        ensureMultiChannelOutputsEnabled();
        refreshChannelPairs();
        if (StandaloneAudioHost::saveDeviceState)
            StandaloneAudioHost::saveDeviceState();
    }

    void ensureMultiChannelOutputsEnabled()
    {
        auto* dev = deviceManager_.getCurrentAudioDevice();
        if (dev == nullptr)
            return;

        const int totalOuts = dev->getOutputChannelNames().size();
        const int activeOuts = dev->getActiveOutputChannels().countNumberOfSetBits();
        if (totalOuts >= 4 && activeOuts < totalOuts)
            enableAllDeviceOutputs();
    }

    void enableAllDeviceOutputs()
    {
        auto* dev = deviceManager_.getCurrentAudioDevice();
        if (dev == nullptr)
            return;

        const int totalOuts = std::min(16, dev->getOutputChannelNames().size());
        if (totalOuts <= 0)
            return;

        updatingDevice_ = true;
        auto setup = deviceManager_.getAudioDeviceSetup();
        setup.useDefaultOutputChannels = false;
        setup.outputChannels.clear();
        setup.outputChannels.setRange(0, totalOuts, true);
        (void) deviceManager_.setAudioDeviceSetup(setup, true);
        updatingDevice_ = false;
        refreshChannelPairs();
    }

    void refreshChannelPairs()
    {
        refreshingUi_ = true;
        mainOutBox_.clear(juce::dontSendNotification);
        cueOutBox_.clear(juce::dontSendNotification);

        juce::StringArray names;
        if (auto* dev = deviceManager_.getCurrentAudioDevice())
            names = dev->getOutputChannelNames();

        const int totalCh = std::max(2, names.size());
        const int numPairs = std::max(1, totalCh / 2);

        cueOutBox_.addItem("None (Monitor Cue/Preview on Main)", 1); // ID 1 => -1

        for (int p = 0; p < numPairs; ++p)
        {
            const int chL = p * 2;
            const int chR = chL + 1;
            const juce::String nL = (chL < names.size()) ? names[chL] : ("Out " + juce::String(chL + 1));
            const juce::String nR = (chR < names.size()) ? names[chR] : ("Out " + juce::String(chR + 1));
            const juce::String label = "Ch " + juce::String(chL + 1) + "-" + juce::String(chR + 1)
                                       + " (" + nL + " / " + nR + ")";
            mainOutBox_.addItem(label, p + 1);
            cueOutBox_.addItem(label, p + 2);
        }

        const int savedMain = std::clamp(proc_.getStandaloneMainOutPair(), 0, numPairs - 1);
        int savedCue = proc_.getStandaloneCueOutPair();
        if (savedCue >= numPairs)
            savedCue = (numPairs >= 2 && savedMain != 1) ? 1 : -1;

        mainOutBox_.setSelectedId(savedMain + 1, juce::dontSendNotification);
        cueOutBox_.setSelectedId(savedCue < 0 ? 1 : (savedCue + 2), juce::dontSendNotification);
        refreshingUi_ = false;
    }

    void applyRoutingSelection()
    {
        if (refreshingUi_)
            return;

        const int mainPair = std::max(0, mainOutBox_.getSelectedId() - 1);
        const int cueId = cueOutBox_.getSelectedId();
        const int cuePair = (cueId <= 1) ? -1 : (cueId - 2);
        proc_.setStandaloneOutputRouting(mainPair, cuePair, true);
    }

    MiniScratchProcessor& proc_;
    juce::AudioDeviceManager& deviceManager_;
    BattleLookAndFeel lookAndFeel_;
    juce::AudioDeviceSelectorComponent deviceSelector_;
    juce::Rectangle<int> routingCardBounds_;

    juce::Label routingTitle_;
    juce::Label hintLabel_;
    juce::Label mainOutLabel_;
    juce::Label cueOutLabel_;
    juce::ComboBox mainOutBox_;
    juce::ComboBox cueOutBox_;
    juce::TextButton enableAllOutBtn_;
    juce::TextButton testMainBtn_;
    juce::TextButton testCueBtn_;

    bool refreshingUi_ { false };
    bool updatingDevice_ { false };
};

} // namespace miniscratch
