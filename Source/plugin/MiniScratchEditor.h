// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../ui/AudioConfigDialog.h"
#include "../ui/BattleLookAndFeel.h"
#include "../ui/CrateAndPresetView.h"
#include "../ui/CrossfaderScopeComponent.h"
#include "../ui/VinylPlatterComponent.h"
#include "../ui/WaveformDisplayComponent.h"
#include "MiniScratchProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <memory>

namespace miniscratch
{

// Vertical DJ Pitch Fader mirroring turntable / MixTrack Go hardware orientation:
// UP = minus (slower, -1.0), CENTER = 0%, DOWN = plus (faster, +1.0).
class DjPitchFaderSlider : public juce::Slider
{
public:
    double proportionOfLengthToValue(double proportion) override
    {
        return juce::Slider::proportionOfLengthToValue(1.0 - proportion);
    }

    double valueToProportionOfLength(double value) override
    {
        return 1.0 - juce::Slider::valueToProportionOfLength(value);
    }
};

// Adaptive Battle-Mixer AudioProcessorEditor for Desktop (macOS/Windows) and iOS/iPadOS.
class MiniScratchEditor : public juce::AudioProcessorEditor,
                          private juce::Timer
{
public:
    explicit MiniScratchEditor(MiniScratchProcessor& proc);
    ~MiniScratchEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    struct DeckUiPanel : public juce::Component
    {
        DeckUiPanel(MiniScratchProcessor& proc, int deckIdx, juce::Colour accent);

        void syncFromSnapshot(const ScratchDeck::UiSnapshot& snap,
                              std::shared_ptr<const LoadedSample> sample);
        void syncPitchControlsUi();
        void paint(juce::Graphics& g) override;
        void resized() override;

        MiniScratchProcessor& proc_;
        int deckIdx_ { 0 };
        juce::Colour accent_;
        juce::Rectangle<int> deckConfigBounds_;

        juce::Label titleLabel_;
        juce::Label bpmBadgeLabel_;
        juce::TextButton loadBtn_ { "LOAD" };
        juce::TextButton playBtn_ { "PLAY" };
        juce::TextButton cueBtn_ { "CUE" };
        juce::TextButton syncBtn_ { "SYNC" };
        juce::TextButton acapellaBtn_ { "ACAPELLA" };
        juce::TextButton instBtn_ { "INST" };
        juce::TextButton pflBtn_ { "PFL" };
        juce::TextButton padModeBtn_ { "CUES" };
        std::array<juce::TextButton, 4> padBtns_;
        std::array<juce::TextButton, 4> stemBtns_;

        DjPitchFaderSlider pitchSlider_;
        juce::Slider filterKnob_;
        juce::Slider levelKnob_;
        juce::Label pitchLabel_;
        juce::Label filterLabel_;
        juce::Label levelLabel_;

        // Per-Deck Preset Settings Bay (Pitch Mode/Range/Snap/Scale/Polarity + Slipmat/Stop/Rev/LowEQ/Loop)
        juce::TextButton pitchModeBtn_ { "%" };
        juce::ComboBox pitchRangeBox_;
        juce::ComboBox pitchOctaveBox_;
        juce::TextButton pitchSnapBtn_ { "SNAP" };
        juce::ComboBox pitchScaleBox_;
        juce::TextButton pitchInvertBtn_ { "INV" };

        juce::Label slipLabel_;
        juce::Slider slipSlider_;
        juce::Label brakeLabel_;
        juce::Slider brakeSlider_;
        juce::TextButton jogRevBtn_ { "REV" };
        juce::TextButton lowEqBtn_ { "LOW" };
        juce::TextButton loopTrackBtn_ { "LOOP" };
        juce::TextButton xfaderBtn_ { "XFADE" };

        juce::AudioProcessorValueTreeState::SliderAttachment pitchAttach_;
        juce::AudioProcessorValueTreeState::SliderAttachment filterAttach_;
        juce::AudioProcessorValueTreeState::SliderAttachment levelAttach_;
        juce::AudioProcessorValueTreeState::SliderAttachment slipAttach_;
        juce::AudioProcessorValueTreeState::SliderAttachment brakeAttach_;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> pitchRangeAttach_;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> pitchOctaveAttach_;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> pitchScaleAttach_;
        juce::AudioProcessorValueTreeState::ButtonAttachment pitchSnapAttach_;
        juce::AudioProcessorValueTreeState::ButtonAttachment pitchInvertAttach_;
        juce::AudioProcessorValueTreeState::ButtonAttachment jogRevAttach_;
        juce::AudioProcessorValueTreeState::ButtonAttachment lowEqAttach_;
        juce::AudioProcessorValueTreeState::ButtonAttachment loopTrackAttach_;
        juce::AudioProcessorValueTreeState::ButtonAttachment xfaderAttach_;

        VinylPlatterComponent platter_;
        WaveformDisplayComponent waveform_;
        std::unique_ptr<juce::FileChooser> fileChooser_;
        PadBank lastPadBank_ { PadBank::HotCues };
        std::array<juce::String, 4> lastHotCueLabels_ {};
    };

    enum class ActiveView : uint8_t
    {
        Battle = 0,
        CrateEditor = 1
    };

    void setActiveView(ActiveView view);
    void openAudioConfigDialog();
    void refreshCrateStrip();
    void timerCallback() override;
    void refreshTopBarBadges();

    MiniScratchProcessor& proc_;
    BattleLookAndFeel lookAndFeel_;

    // Top bar
    juce::TextButton modeToggleBtn_;
    juce::TextButton crateViewBtn_ { "CRATE / PRESETS" };
    juce::TextButton audioCfgBtn_ { "AUDIO" };
    juce::TextButton blePairBtn_ { "BLE MIDI" };
    juce::TextButton flipBtn_ { "FLIP" };
    juce::TextButton recWavBtn_ { "REC WAV" };
    juce::TextButton exitBtn_ { "EXIT" };
    juce::Label statusLabel_;
    juce::AudioProcessorValueTreeState::ButtonAttachment flipAttach_;

    // Live Virtual Crate Browse Strip (visible in Battle View — mirrors hardware Browse Wheel!)
    juce::TextButton cratePrevBtn_ { "<" };
    juce::TextButton crateNextBtn_ { ">" };
    juce::Label crateStripLabel_;
    juce::TextButton cratePreviewBtn_ { "PREVIEW" };
    juce::TextButton crateLoad1Btn_ { "LOAD D1" };
    juce::TextButton crateLoad2Btn_ { "LOAD D2" };

    // Battle View + Virtual Crate & Preset Editor
    juce::Rectangle<int> crateStripBounds_;
    DeckUiPanel deck1Panel_;
    CrossfaderScopeComponent mixerPanel_;
    DeckUiPanel deck2Panel_;
    CrateAndPresetView cratePresetView_;
    ActiveView activeView_ { ActiveView::Battle };
    uint32_t lastCrateStripRev_ { 0 };
    bool steamDeckMode_ { false };
};

} // namespace miniscratch
