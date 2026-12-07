// SPDX-License-Identifier: GPL-3.0-or-later
#include "MiniScratchEditor.h"

#include <juce_audio_devices/juce_audio_devices.h>

namespace miniscratch
{

// ==============================================================================
// DeckUiPanel
// ==============================================================================
MiniScratchEditor::DeckUiPanel::DeckUiPanel(MiniScratchProcessor& proc, int deckIdx, juce::Colour accent)
    : proc_(proc),
      deckIdx_(deckIdx),
      accent_(accent),
      pitchAttach_(proc.apvts(), deckIdx == 0 ? "deck1Pitch" : "deck2Pitch", pitchSlider_),
      filterAttach_(proc.apvts(), deckIdx == 0 ? "deck1Filter" : "deck2Filter", filterKnob_),
      levelAttach_(proc.apvts(), deckIdx == 0 ? "deck1Level" : "deck2Level", levelKnob_),
      slipAttach_(proc.apvts(), deckIdx == 0 ? "deck1Slipmat" : "deck2Slipmat", slipSlider_),
      brakeAttach_(proc.apvts(), deckIdx == 0 ? "deck1BrakeTime" : "deck2BrakeTime", brakeSlider_),
      pitchSnapAttach_(proc.apvts(), deckIdx == 0 ? "deck1PitchSnap" : "deck2PitchSnap", pitchSnapBtn_),
      pitchInvertAttach_(proc.apvts(), deckIdx == 0 ? "deck1PitchInvert" : "deck2PitchInvert", pitchInvertBtn_),
      jogRevAttach_(proc.apvts(), deckIdx == 0 ? "deck1JogReverse" : "deck2JogReverse", jogRevBtn_),
      lowEqAttach_(proc.apvts(), deckIdx == 0 ? "deck1LowEq" : "deck2LowEq", lowEqBtn_),
      loopTrackAttach_(proc.apvts(), deckIdx == 0 ? "deck1LoopTrack" : "deck2LoopTrack", loopTrackBtn_),
      xfaderAttach_(proc.apvts(), deckIdx == 0 ? "deck1Xfader" : "deck2Xfader", xfaderBtn_),
      platter_(deckIdx, accent),
      waveform_(deckIdx, accent)
{
    titleLabel_.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    titleLabel_.setColour(juce::Label::textColourId, BattlePalette::kText0);
    addAndMakeVisible(titleLabel_);

    bpmBadgeLabel_.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    bpmBadgeLabel_.setColour(juce::Label::textColourId, accent_);
    bpmBadgeLabel_.setColour(juce::Label::backgroundColourId, juce::Colour(0xff070a10));
    bpmBadgeLabel_.setColour(juce::Label::outlineColourId, accent_.withAlpha(0.45f));
    bpmBadgeLabel_.setJustificationType(juce::Justification::centred);
    bpmBadgeLabel_.setText("92.0 BPM", juce::dontSendNotification);
    addAndMakeVisible(bpmBadgeLabel_);

    auto wireSimple = [&](juce::TextButton& b, ControlId cid, const juce::String& accentHex, bool isTransport = false) {
        b.getProperties().set("accent", accentHex);
        if (isTransport)
            b.getProperties().set("transport", true);
        b.onClick = [this, cid] {
            ControlEvent evt {};
            evt.deck = static_cast<uint8_t>(deckIdx_);
            evt.id = cid;
            evt.intValue = 1;
            evt.flags = 0x01u;
            proc_.pushUiControlEvent(evt);
        };
        addAndMakeVisible(b);
    };

    const juce::String hex = accent_.toString();
    wireSimple(playBtn_, ControlId::PlayPause, "ff20f08b", true);
    wireSimple(cueBtn_, ControlId::CueButton, "ffff2e55", true);
    wireSimple(syncBtn_, ControlId::SyncButton, "ff00e5ff", true);
    wireSimple(acapellaBtn_, ControlId::AcapellaToggle, "ff20f08b");
    wireSimple(instBtn_, ControlId::InstrumentalToggle, "ff1ea7ff");
    wireSimple(pflBtn_, ControlId::PflCueToggle, "ffff2e55");
    wireSimple(padModeBtn_, ControlId::PadModeCycle, hex);

    loadBtn_.getProperties().set("accent", hex);
    loadBtn_.onClick = [this] {
        fileChooser_ = std::make_unique<juce::FileChooser>(
            "Load Scratch Sample / Beat (WAV, MP3, FLAC, AIFF)",
            juce::File::getSpecialLocation(juce::File::userMusicDirectory),
            "*.wav;*.mp3;*.flac;*.aiff;*.aif;*.ogg");
        fileChooser_->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                | juce::FileBrowserComponent::canSelectDirectories,
            [this](const juce::FileChooser& fc) {
                const auto res = fc.getResult();
                if (res.exists())
                    (void) proc_.loadAudioFileToDeck(deckIdx_, res);
            });
    };
    addAndMakeVisible(loadBtn_);

    const std::array<const char*, 4> stemLabels { "VOC", "DRM", "BAS", "MEL" };
    for (int i = 0; i < 4; ++i)
    {
        auto& sb = stemBtns_[static_cast<size_t>(i)];
        sb.setButtonText(stemLabels[static_cast<size_t>(i)]);
        sb.getProperties().set("accent", "ff10e88a");
        sb.onClick = [this, i] {
            ControlEvent evt {};
            evt.deck = static_cast<uint8_t>(deckIdx_);
            evt.id = ControlId::StemMuteToggle;
            evt.intValue = i;
            proc_.pushUiControlEvent(evt);
        };
        addAndMakeVisible(sb);
    }

    const std::array<const char*, 4> hotCueAccents { "ff1ea7ff", "ffff6e1a", "ff20f08b", "ffff2e55" };
    for (int i = 0; i < 4; ++i)
    {
        auto& pb = padBtns_[static_cast<size_t>(i)];
        pb.setButtonText("PAD " + juce::String(i + 1));
        pb.getProperties().set("accent", hotCueAccents[static_cast<size_t>(i)]);
        pb.getProperties().set("pad", true);
        pb.onClick = [this, i] {
            ControlEvent evt {};
            evt.deck = static_cast<uint8_t>(deckIdx_);
            evt.intValue = i;
            evt.flags = 0x01u;
            switch (lastPadBank_)
            {
                case PadBank::HotCues:
                    evt.id = juce::ModifierKeys::currentModifiers.isShiftDown()
                                 ? ControlId::HotCueSliceLoop
                                 : ControlId::HotCueTrigger;
                    break;
                case PadBank::LoopsGo:    evt.id = ControlId::AutoLoopToggle; break;
                case PadBank::PadFxGo:    evt.id = ControlId::PadFxGate; break;
                case PadBank::PitchSynth:
                    evt.id = ControlId::PitchSynthNote;
                    evt.intValue = proc_.engine().deck(deckIdx_).pitchSynth().getPadSemitone(i);
                    break;
                case PadBank::Stems:      evt.id = ControlId::StemMuteToggle; break;
            }
            proc_.pushUiControlEvent(evt);
        };
        addAndMakeVisible(pb);
    }

    pitchSlider_.setSliderStyle(juce::Slider::LinearVertical);
    pitchSlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    pitchSlider_.setDoubleClickReturnValue(true, 0.0);
    pitchSlider_.getProperties().set("bipolarPitch", true);
    pitchSlider_.setColour(juce::Slider::trackColourId, accent_);
    addAndMakeVisible(pitchSlider_);

    auto setupKnob = [&](juce::Slider& k, juce::Colour c, bool bipolar) {
        k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        k.setColour(juce::Slider::trackColourId, c);
        k.getProperties().set("bipolar", bipolar);
        if (bipolar)
            k.setDoubleClickReturnValue(true, 0.0);
        addAndMakeVisible(k);
    };
    setupKnob(filterKnob_, BattlePalette::kCyan, true);
    setupKnob(levelKnob_, accent_, false);

    auto setupTinyLabel = [&](juce::Label& lbl, const juce::String& text, juce::Colour col) {
        lbl.setText(text, juce::dontSendNotification);
        lbl.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        lbl.setColour(juce::Label::textColourId, col);
        lbl.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(lbl);
    };
    setupTinyLabel(filterLabel_, "FILT", BattlePalette::kCyan);
    setupTinyLabel(levelLabel_, "LVL", accent_);
    setupTinyLabel(pitchLabel_, "0%", BattlePalette::kText1);

    // --- Per-Deck Preset Settings Bay (Pitch + Vinyl Physics + Deck Flags) ---
    const juce::String pfx = (deckIdx_ == 0) ? "deck1" : "deck2";
    const juce::String pm(juce::CharPointer_UTF8("\xc2\xb1"));

    pitchModeBtn_.setClickingTogglesState(true);
    pitchModeBtn_.getProperties().set("accent", "ff00e5ff");
    pitchModeBtn_.setTooltip("Toggle this deck between % Pitch Mode and Octave Pitch Mode");
    pitchModeBtn_.onClick = [this, pfx] {
        if (auto* p = proc_.apvts().getParameter(pfx + "PitchMode"))
        {
            const float targetIdx = pitchModeBtn_.getToggleState() ? 1.0f : 0.0f;
            p->setValueNotifyingHost(p->convertTo0to1(targetIdx));
        }
        syncPitchControlsUi();
    };
    addAndMakeVisible(pitchModeBtn_);

    pitchRangeBox_.addItemList(
        juce::StringArray { pm + "6%", pm + "8%", pm + "10%", pm + "16%", pm + "25%", pm + "50%", pm + "100%" },
        1);
    pitchRangeBox_.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(pitchRangeBox_);
    pitchRangeAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        proc_.apvts(), pfx + "PitchRange", pitchRangeBox_);

    pitchOctaveBox_.addItemList(
        juce::StringArray { pm + "1 Oct", pm + "2 Oct", pm + "3 Oct", pm + "4 Oct", pm + "5 Oct", pm + "6 Oct" },
        1);
    pitchOctaveBox_.setJustificationType(juce::Justification::centred);
    addChildComponent(pitchOctaveBox_);
    pitchOctaveAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        proc_.apvts(), pfx + "PitchOctaveRange", pitchOctaveBox_);

    juce::StringArray scaleItems;
    for (const char* name : PitchQuantizer::kScaleNames)
        scaleItems.add(name);
    pitchScaleBox_.addItemList(scaleItems, 1);
    pitchScaleBox_.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(pitchScaleBox_);
    pitchScaleAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        proc_.apvts(), pfx + "PitchScale", pitchScaleBox_);

    auto setupDeckFlag = [&](juce::TextButton& b, const juce::String& accentHex, const juce::String& tip) {
        b.setClickingTogglesState(true);
        b.getProperties().set("accent", accentHex);
        b.setTooltip(tip);
        addAndMakeVisible(b);
    };
    setupDeckFlag(pitchSnapBtn_, "ff20f08b", "Fretted Pitch Snap to nearest scale/chord note (Octave mode only)");
    setupDeckFlag(pitchInvertBtn_, "ff00e5ff", "Swap pitch fader polarity on this deck (UP = + / DOWN = -)");
    setupDeckFlag(jogRevBtn_, "ffff2e55", "Reverse platter scratch direction on this deck");
    setupDeckFlag(lowEqBtn_, "ff00e5ff", "Switch Filter knob to Low-EQ bass cut on this deck");
    setupDeckFlag(loopTrackBtn_, "ff20f08b", "Loop track continuously at end of sample");
    setupDeckFlag(xfaderBtn_, hex, "XFADE = faded/cut by crossfader | THRU = passthrough (always audible)");

    auto setupCompactSlider = [&](juce::Slider& s, const juce::String& suffix, juce::Colour col, int boxW) {
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, boxW, 18);
        s.setTextValueSuffix(suffix);
        s.setColour(juce::Slider::trackColourId, col);
        addAndMakeVisible(s);
    };
    setupTinyLabel(slipLabel_, "SLIP", BattlePalette::kText2);
    setupCompactSlider(slipSlider_, "", accent_, 36);
    slipSlider_.setTooltip("Slipmat tightness for this deck (0.0 loose .. 1.0 tight)");

    setupTinyLabel(brakeLabel_, "STOP", BattlePalette::kText2);
    setupCompactSlider(brakeSlider_, "s", BattlePalette::kCyan, 42);
    brakeSlider_.setTooltip("Turntable slow-down / tape-stop length on Pause for this deck (0.02s - 4.00s)");

    platter_.onControlEvent = [this](const ControlEvent& evt) { proc_.pushUiControlEvent(evt); };
    waveform_.onControlEvent = [this](const ControlEvent& evt) { proc_.pushUiControlEvent(evt); };
    addAndMakeVisible(platter_);
    addAndMakeVisible(waveform_);
    syncPitchControlsUi();
}

void MiniScratchEditor::DeckUiPanel::syncPitchControlsUi()
{
    const juce::String pfx = (deckIdx_ == 0) ? "deck1" : "deck2";
    const auto* modeRaw = proc_.apvts().getRawParameterValue(pfx + "PitchMode");
    const auto* snapRaw = proc_.apvts().getRawParameterValue(pfx + "PitchSnap");
    const bool isOctave = (modeRaw != nullptr) && (modeRaw->load(std::memory_order_relaxed) >= 0.5f);
    const bool isSnap = (snapRaw != nullptr) && (snapRaw->load(std::memory_order_relaxed) >= 0.5f);

    pitchModeBtn_.setToggleState(isOctave, juce::dontSendNotification);
    pitchModeBtn_.setButtonText(isOctave ? "OCT" : "%");
    pitchRangeBox_.setVisible(! isOctave);
    pitchOctaveBox_.setVisible(isOctave);

    pitchSnapBtn_.setEnabled(isOctave);
    pitchScaleBox_.setEnabled(isOctave && isSnap);

    const auto* xfRaw = proc_.apvts().getRawParameterValue(pfx + "Xfader");
    const bool routedToXf = (xfRaw != nullptr) && (xfRaw->load(std::memory_order_relaxed) >= 0.5f);
    xfaderBtn_.setButtonText(routedToXf ? "XFADE" : "THRU");
}

void MiniScratchEditor::DeckUiPanel::syncFromSnapshot(const ScratchDeck::UiSnapshot& snap,
                                                      std::shared_ptr<const LoadedSample> sample)
{
    const juce::String deckTag = (deckIdx_ == 0) ? "D1  " : "D2  ";
    titleLabel_.setText(deckTag + (sample != nullptr ? sample->name : "Empty"), juce::dontSendNotification);

    const double liveRate = (snap.pitchMode == PitchMode::Octave)
                                ? PitchQuantizer::semitonesToRatio(snap.effectivePitchSemitones)
                                : std::max(0.0, 1.0 + snap.signedPitchNormalized * (snap.pitchRangePercent * 0.01));
    const double effBpm = snap.bpm * liveRate;
    bpmBadgeLabel_.setText(juce::String(effBpm, 1) + " BPM", juce::dontSendNotification);

    const bool isOctave = (snap.pitchMode == PitchMode::Octave);
    const bool isSnapped = isOctave && snap.pitchSnapEnabled;
    if (isOctave)
    {
        if (isSnapped)
        {
            const int st = static_cast<int>(std::lround(snap.effectivePitchSemitones));
            pitchLabel_.setText((st > 0 ? "+" : "") + juce::String(st) + "st", juce::dontSendNotification);
            pitchLabel_.setColour(juce::Label::textColourId, BattlePalette::kEmerald);
        }
        else
        {
            const double st = snap.effectivePitchSemitones;
            pitchLabel_.setText((st >= 0.0 ? "+" : "") + juce::String(st, 1) + "st", juce::dontSendNotification);
            pitchLabel_.setColour(juce::Label::textColourId, BattlePalette::kCyan);
        }
    }
    else
    {
        const double pitchPct = snap.signedPitchNormalized * snap.pitchRangePercent;
        pitchLabel_.setText((pitchPct >= 0.0 ? "+" : "") + juce::String(pitchPct, 1) + "%",
                            juce::dontSendNotification);
        pitchLabel_.setColour(juce::Label::textColourId, BattlePalette::kText1);
    }

    const bool prevInv = static_cast<bool>(pitchSlider_.getProperties().getWithDefault("pitchInverted", false));
    const bool prevSnap = static_cast<bool>(pitchSlider_.getProperties().getWithDefault("pitchSnapped", false));
    const int prevOcts = static_cast<int>(pitchSlider_.getProperties().getWithDefault("pitchFretOctaves", 0));
    const int curOcts = isOctave ? snap.pitchOctaveRange : 0;
    if (prevInv != snap.pitchPolarityInverted || prevSnap != isSnapped || prevOcts != curOcts)
    {
        pitchSlider_.getProperties().set("pitchInverted", snap.pitchPolarityInverted);
        pitchSlider_.getProperties().set("pitchSnapped", isSnapped);
        pitchSlider_.getProperties().set("pitchFretOctaves", curOcts);
        pitchSlider_.repaint();
    }
    if (snap.lowEqMode)
        filterLabel_.setText("LOW", juce::dontSendNotification);
    else if (snap.filterKnob < -0.04f)
        filterLabel_.setText("LPF", juce::dontSendNotification);
    else if (snap.filterKnob > 0.04f)
        filterLabel_.setText("HPF", juce::dontSendNotification);
    else
        filterLabel_.setText("FILT", juce::dontSendNotification);

    playBtn_.setToggleState(snap.playing, juce::dontSendNotification);
    acapellaBtn_.setToggleState(snap.acapella, juce::dontSendNotification);
    instBtn_.setToggleState(snap.instrumental, juce::dontSendNotification);
    pflBtn_.setToggleState(snap.pflActive, juce::dontSendNotification);

    for (size_t i = 0; i < 4; ++i)
        stemBtns_[i].setToggleState(! snap.stemMuted[i], juce::dontSendNotification);

    if (snap.activePadBank != lastPadBank_)
    {
        lastPadBank_ = snap.activePadBank;
        static constexpr std::array<const char*, 5> kBankNames { "CUES", "LOOPS", "PAD FX", "SYNTH", "STEMS" };
        padModeBtn_.setButtonText(kBankNames[static_cast<size_t>(lastPadBank_)]);

        static constexpr std::array<std::array<const char*, 4>, 5> kPadNames {{
            { "C1 AHH", "C2 FRESH", "C3 BEEP", "C4 YEAH" },
            { "1/4",    "1/2",      "1 BAR",   "4 BAR" },
            { "TRANS",  "ECHO",     "BRAKE",   "REV" },
            { "ROOT",   "+3 st",    "+5 st",   "+7 st" },
            { "VOC",    "DRM",      "BAS",     "MEL" }
        }};
        for (size_t i = 0; i < 4; ++i)
            padBtns_[i].setButtonText(kPadNames[static_cast<size_t>(lastPadBank_)][i]);
        lastHotCueLabels_ = {};
    }

    if (lastPadBank_ == PadBank::HotCues)
    {
        const auto customLabels = proc_.getDeckPadLabels(deckIdx_);
        if (customLabels != lastHotCueLabels_)
        {
            lastHotCueLabels_ = customLabels;
            for (size_t i = 0; i < 4; ++i)
                padBtns_[i].setButtonText(customLabels[i]);
        }
    }

    for (size_t i = 0; i < 4; ++i)
    {
        const bool isSliceLoopPad = (lastPadBank_ == PadBank::HotCues) && (snap.sliceLoopPad == static_cast<int>(i));
        padBtns_[i].setToggleState(isSliceLoopPad, juce::dontSendNotification);
    }

    syncPitchControlsUi();
    platter_.setVisualState(snap.platterAngleRad, snap.touched, snap.playing, snap.currentVelocity,
                            snap.playheadNorm, effBpm);
    waveform_.setVisualState(std::move(sample), snap.playheadNorm, snap.hotCues,
                             snap.loopActive, snap.loopStartNorm, snap.loopEndNorm);
    platter_.repaint();
    waveform_.repaint();
}

void MiniScratchEditor::DeckUiPanel::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    BattleLookAndFeel::drawAnodizedPanel(g, bounds, 10.0f, accent_.withAlpha(0.38f));

    // Signature Serato / Pioneer glowing colored top deck identity stripe
    const auto stripe = juce::Rectangle<float>(bounds.getX() + 14.0f, bounds.getY() + 1.0f,
                                               std::max(24.0f, bounds.getWidth() - 28.0f), 3.0f);
    g.setColour(accent_);
    g.fillRoundedRectangle(stripe, 1.5f);

    // Recessed per-deck preset configuration bay below the performance pads
    if (! deckConfigBounds_.isEmpty())
    {
        const auto cb = deckConfigBounds_.toFloat();
        g.setColour(juce::Colour(0xff080b12));
        g.fillRoundedRectangle(cb, 7.0f);
        g.setColour(accent_.withAlpha(0.26f));
        g.drawRoundedRectangle(cb.reduced(0.5f), 7.0f, 1.0f);
    }
}

void MiniScratchEditor::DeckUiPanel::resized()
{
    auto r = getLocalBounds().reduced(10);
    r.removeFromTop(2);

    // Header row: Deck Title + Live BPM Badge + PFL + LOAD
    auto top = r.removeFromTop(24);
    loadBtn_.setBounds(top.removeFromRight(52));
    top.removeFromRight(5);
    pflBtn_.setBounds(top.removeFromRight(40));
    top.removeFromRight(5);
    bpmBadgeLabel_.setBounds(top.removeFromRight(72));
    top.removeFromRight(6);
    titleLabel_.setBounds(top);
    r.removeFromTop(6);

    // Waveform
    waveform_.setBounds(r.removeFromTop(64));
    r.removeFromTop(6);

    // Bottom: Per-Deck Preset Settings Bay (2 compact rows: Pitch + Vinyl/Flags)
    deckConfigBounds_ = r.removeFromBottom(56);
    auto cfg = deckConfigBounds_.reduced(6, 5);
    auto pitchRow = cfg.removeFromTop(21);
    pitchModeBtn_.setBounds(pitchRow.removeFromLeft(36));
    pitchRow.removeFromLeft(4);
    const auto rangeBounds = pitchRow.removeFromLeft(74);
    pitchRangeBox_.setBounds(rangeBounds);
    pitchOctaveBox_.setBounds(rangeBounds);
    pitchRow.removeFromLeft(4);
    pitchSnapBtn_.setBounds(pitchRow.removeFromLeft(48));
    pitchRow.removeFromLeft(4);
    pitchInvertBtn_.setBounds(pitchRow.removeFromRight(40));
    pitchRow.removeFromRight(4);
    pitchScaleBox_.setBounds(pitchRow);

    cfg.removeFromTop(4);
    auto vinylRow = cfg.removeFromTop(21);
    xfaderBtn_.setBounds(vinylRow.removeFromRight(46));
    vinylRow.removeFromRight(3);
    loopTrackBtn_.setBounds(vinylRow.removeFromRight(38));
    vinylRow.removeFromRight(3);
    lowEqBtn_.setBounds(vinylRow.removeFromRight(34));
    vinylRow.removeFromRight(3);
    jogRevBtn_.setBounds(vinylRow.removeFromRight(34));
    vinylRow.removeFromRight(6);

    const int halfSliderW = (vinylRow.getWidth() - 6) / 2;
    auto slipArea = vinylRow.removeFromLeft(halfSliderW);
    slipLabel_.setBounds(slipArea.removeFromLeft(28));
    slipSlider_.setBounds(slipArea);
    vinylRow.removeFromLeft(6);
    brakeLabel_.setBounds(vinylRow.removeFromLeft(30));
    brakeSlider_.setBounds(vinylRow);
    r.removeFromBottom(6);

    // Above Deck Config Bay: 4 Performance Pads, 4-Stem Matrix, Transport Row
    auto pRow = r.removeFromBottom(32);
    const int pw = (pRow.getWidth() - 15) / 4;
    for (int i = 0; i < 4; ++i)
    {
        padBtns_[static_cast<size_t>(i)].setBounds(pRow.removeFromLeft(pw));
        pRow.removeFromLeft(5);
    }
    r.removeFromBottom(5);

    auto sRow = r.removeFromBottom(22);
    padModeBtn_.setBounds(sRow.removeFromLeft(66));
    sRow.removeFromLeft(6);
    const int sw = (sRow.getWidth() - 12) / 4;
    for (int i = 0; i < 4; ++i)
    {
        stemBtns_[static_cast<size_t>(i)].setBounds(sRow.removeFromLeft(sw));
        sRow.removeFromLeft(4);
    }
    r.removeFromBottom(5);

    auto tRow = r.removeFromBottom(26);
    const int tw = (tRow.getWidth() - 20) / 5;
    playBtn_.setBounds(tRow.removeFromLeft(tw)); tRow.removeFromLeft(5);
    cueBtn_.setBounds(tRow.removeFromLeft(tw)); tRow.removeFromLeft(5);
    syncBtn_.setBounds(tRow.removeFromLeft(tw)); tRow.removeFromLeft(5);
    acapellaBtn_.setBounds(tRow.removeFromLeft(tw)); tRow.removeFromLeft(5);
    instBtn_.setBounds(tRow);
    r.removeFromBottom(6);

    // Remaining middle section: Platter + Filter/Level Knobs + Pitch Fader
    auto mid = r;
    auto rightStrip = mid.removeFromRight(98);
    auto pitchCol = rightStrip.removeFromRight(48);
    pitchLabel_.setBounds(pitchCol.removeFromBottom(14));
    pitchSlider_.setBounds(pitchCol);

    rightStrip.removeFromRight(4);
    auto knobHalf = rightStrip.getHeight() / 2;
    auto filtArea = rightStrip.removeFromTop(knobHalf);
    filterLabel_.setBounds(filtArea.removeFromBottom(14));
    filterKnob_.setBounds(filtArea);

    auto lvlArea = rightStrip;
    levelLabel_.setBounds(lvlArea.removeFromBottom(14));
    levelKnob_.setBounds(lvlArea);

    platter_.setBounds(mid);
}

// ==============================================================================
// MiniScratchEditor
// ==============================================================================
MiniScratchEditor::MiniScratchEditor(MiniScratchProcessor& proc)
    : AudioProcessorEditor(proc),
      proc_(proc),
      flipAttach_(proc.apvts(), "flipMode", flipBtn_),
      deck1Panel_(proc, 0, BattlePalette::kDeck1),
      mixerPanel_(proc),
      deck2Panel_(proc, 1, BattlePalette::kDeck2),
      cratePresetView_(proc)
{
    setLookAndFeel(&lookAndFeel_);

    modeToggleBtn_.getProperties().set("accent", "ff20f08b");
    modeToggleBtn_.onClick = [this] {
        const auto next = (proc_.getInputMode() == InputMode::MidiDawRecord)
                              ? InputMode::HidDirect
                              : InputMode::MidiDawRecord;
        proc_.setInputMode(next);
        refreshTopBarBadges();
    };
    addAndMakeVisible(modeToggleBtn_);

    crateViewBtn_.setClickingTogglesState(true);
    crateViewBtn_.getProperties().set("accent", "ffff6e1a");
    crateViewBtn_.onClick = [this] {
        setActiveView(crateViewBtn_.getToggleState() ? ActiveView::CrateEditor : ActiveView::Battle);
    };
    addAndMakeVisible(crateViewBtn_);

    audioCfgBtn_.getProperties().set("accent", "ff20f08b");
    audioCfgBtn_.onClick = [this] { openAudioConfigDialog(); };
    audioCfgBtn_.setVisible(StandaloneAudioHost::getDeviceManager != nullptr);
    addAndMakeVisible(audioCfgBtn_);

    blePairBtn_.getProperties().set("accent", "ff00e5ff");
    blePairBtn_.onClick = [] {
        if (juce::BluetoothMidiDevicePairingDialogue::isAvailable())
            juce::BluetoothMidiDevicePairingDialogue::open();
    };
    blePairBtn_.setVisible(juce::BluetoothMidiDevicePairingDialogue::isAvailable());
    addAndMakeVisible(blePairBtn_);

    flipBtn_.setClickingTogglesState(true);
    flipBtn_.getProperties().set("accent", "ff00e5ff");
    addAndMakeVisible(flipBtn_);

    recWavBtn_.getProperties().set("accent", "ffff2e55");
    recWavBtn_.onClick = [this] {
        proc_.toggleSessionRecording();
        refreshTopBarBadges();
    };
    addAndMakeVisible(recWavBtn_);

    steamDeckMode_ = (StandaloneAudioHost::getDeviceManager != nullptr)
                     && StandaloneAudioHost::isSteamDeckEnvironment();

    exitBtn_.getProperties().set("accent", "ffff2e55");
    exitBtn_.onClick = [] {
        if (auto* app = juce::JUCEApplicationBase::getInstance())
            app->systemRequestedQuit();
    };
    exitBtn_.setVisible(steamDeckMode_);
    addAndMakeVisible(exitBtn_);

    statusLabel_.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    statusLabel_.setColour(juce::Label::textColourId, BattlePalette::kText1);
    statusLabel_.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(statusLabel_);

    // Live Virtual Crate Browse Strip (visible in Battle View)
    cratePrevBtn_.getProperties().set("accent", "ffff6e1a");
    cratePrevBtn_.onClick = [this] { proc_.scrollCrateSelection(-1); };
    addAndMakeVisible(cratePrevBtn_);

    crateNextBtn_.getProperties().set("accent", "ffff6e1a");
    crateNextBtn_.onClick = [this] { proc_.scrollCrateSelection(1); };
    addAndMakeVisible(crateNextBtn_);

    crateStripLabel_.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    crateStripLabel_.setColour(juce::Label::textColourId, BattlePalette::kText0);
    addAndMakeVisible(crateStripLabel_);

    cratePreviewBtn_.getProperties().set("accent", "ff20f08b");
    cratePreviewBtn_.onClick = [this] { proc_.togglePreviewSelectedPreset(); };
    addAndMakeVisible(cratePreviewBtn_);

    crateLoad1Btn_.getProperties().set("accent", "ff1ea7ff");
    crateLoad1Btn_.onClick = [this] { (void) proc_.loadSelectedPresetToDeck(0); };
    addAndMakeVisible(crateLoad1Btn_);

    crateLoad2Btn_.getProperties().set("accent", "ffff6e1a");
    crateLoad2Btn_.onClick = [this] { (void) proc_.loadSelectedPresetToDeck(1); };
    addAndMakeVisible(crateLoad2Btn_);

    addAndMakeVisible(deck1Panel_);
    addAndMakeVisible(mixerPanel_);
    addAndMakeVisible(deck2Panel_);
    addChildComponent(cratePresetView_);

    setResizable(true, true);
    setResizeLimits(920, 580, 1920, 1200);
    if (steamDeckMode_)
    {
        setSize(1280, 800);
        if (StandaloneAudioHost::configureSteamDeckWindow != nullptr)
        {
            juce::MessageManager::callAsync([] {
                if (StandaloneAudioHost::configureSteamDeckWindow != nullptr)
                    StandaloneAudioHost::configureSteamDeckWindow();
            });
        }
    }
    else
    {
        setSize(1240, 700);
    }

    refreshTopBarBadges();
    refreshCrateStrip();
    startTimerHz(60);
}

MiniScratchEditor::~MiniScratchEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void MiniScratchEditor::setActiveView(ActiveView view)
{
    activeView_ = view;
    const bool isBattle = (activeView_ == ActiveView::Battle);
    const bool isCrate = (activeView_ == ActiveView::CrateEditor);

    crateViewBtn_.setToggleState(isCrate, juce::dontSendNotification);

    cratePrevBtn_.setVisible(isBattle);
    crateNextBtn_.setVisible(isBattle);
    crateStripLabel_.setVisible(isBattle);
    cratePreviewBtn_.setVisible(isBattle);
    crateLoad1Btn_.setVisible(isBattle);
    crateLoad2Btn_.setVisible(isBattle);

    deck1Panel_.setVisible(isBattle);
    mixerPanel_.setVisible(isBattle);
    deck2Panel_.setVisible(isBattle);
    cratePresetView_.setVisible(isCrate);

    if (isCrate)
        cratePresetView_.syncFromProcessor(true);
    resized();
}

void MiniScratchEditor::openAudioConfigDialog()
{
    if (! StandaloneAudioHost::getDeviceManager)
        return;
    auto* dm = StandaloneAudioHost::getDeviceManager();
    if (dm == nullptr)
        return;

    auto panel = std::make_unique<AudioConfigPanel>(proc_, *dm);

    juce::DialogWindow::LaunchOptions opts;
    opts.content.setOwned(panel.release());
    opts.dialogTitle = "MiniScratch Audio Interface & Main / Cue Routing";
    opts.dialogBackgroundColour = BattlePalette::kBg0;
    opts.escapeKeyTriggersCloseButton = true;
    opts.useNativeTitleBar = true;
    opts.resizable = false;
    opts.launchAsync();
}

void MiniScratchEditor::refreshCrateStrip()
{
    const bool prevOn = proc_.engine().isPreviewPlaying();
    cratePreviewBtn_.setToggleState(prevOn, juce::dontSendNotification);
    cratePreviewBtn_.setButtonText(prevOn ? "STOP PREV" : "PREVIEW");

    const uint32_t rev = proc_.getCrateRevision();
    if (rev == lastCrateStripRev_)
        return;
    lastCrateStripRev_ = rev;

    const auto crate = proc_.getCrateSnapshot();
    if (crate.presets.empty())
    {
        crateStripLabel_.setText("CRATE: (Empty)", juce::dontSendNotification);
        return;
    }

    const int idx = std::clamp(crate.selectedIndex, 0, static_cast<int>(crate.presets.size()) - 1);
    const auto& p = crate.presets[static_cast<size_t>(idx)];
    const juce::String modeTag = (p.pitchMode == PitchMode::Octave)
                                     ? ("OCT " + juce::String(p.pitchOctaveRange)
                                        + (p.pitchSnapEnabled ? (" " + CrateStore::pitchScaleToString(p.pitchScale)) : ""))
                                     : (juce::String(static_cast<int>(std::lround(p.pitchRangePercent))) + "%");
    crateStripLabel_.setText("CRATE [" + juce::String(idx + 1) + "/" + juce::String(crate.presets.size())
                                 + "]  " + p.name + "  (" + modeTag + juce::String::fromUTF8(" \xc2\xb7 ") + juce::String(p.bpm, 0) + " BPM)",
                             juce::dontSendNotification);
}

void MiniScratchEditor::refreshTopBarBadges()
{
    const bool isMidi = (proc_.getInputMode() == InputMode::MidiDawRecord);
    modeToggleBtn_.setButtonText(isMidi ? "MODE: MIDI (DAW REC)" : "MODE: HID / DIRECT");
    modeToggleBtn_.setToggleState(isMidi, juce::dontSendNotification);

    const bool rec = proc_.engine().recorder().isRecording();
    recWavBtn_.setButtonText(rec ? "STOP REC" : "REC WAV");
    recWavBtn_.setToggleState(rec, juce::dontSendNotification);

    statusLabel_.setText(proc_.getHardwareStatusText()
                             + "  |  " + juce::String(proc_.engine().getHostBpm(), 1) + " BPM",
                         juce::dontSendNotification);
}

void MiniScratchEditor::paint(juce::Graphics& g)
{
    // Deep obsidian DJ battle chassis with subtle center console glow
    g.fillAll(BattlePalette::kBg0);
    juce::ColourGradient chassisGlow(juce::Colour(0xff101828).withAlpha(0.55f),
                                     static_cast<float>(getWidth()) * 0.5f,
                                     static_cast<float>(getHeight()) * 0.45f,
                                     BattlePalette::kBg0,
                                     static_cast<float>(getWidth()) * 0.5f,
                                     static_cast<float>(getHeight()),
                                     true);
    g.setGradientFill(chassisGlow);
    g.fillRect(getLocalBounds());

    // Brushed anodized aluminum top console header bar
    const int topBarH = steamDeckMode_ ? 50 : 44;
    juce::ColourGradient topGrad(juce::Colour(0xff171e2c), 0.0f, 0.0f,
                                 juce::Colour(0xff0b0f18), 0.0f, static_cast<float>(topBarH), false);
    g.setGradientFill(topGrad);
    g.fillRect(0, 0, getWidth(), topBarH);

    // Top specular glint & bottom metallic divider
    g.setColour(BattlePalette::kSpec);
    g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));
    g.setColour(BattlePalette::kLine);
    g.drawHorizontalLine(topBarH - 1, 0.0f, static_cast<float>(getWidth()));
    g.setColour(juce::Colours::black.withAlpha(0.65f));
    g.drawHorizontalLine(topBarH, 0.0f, static_cast<float>(getWidth()));

    // Two-tone Serato / Pioneer style engraved brand wordmark: MINI (white) + SCRATCH (amber)
    const int logoY = (topBarH - 24) / 2;
    g.setFont(juce::FontOptions(15.5f, juce::Font::bold));
    g.setColour(BattlePalette::kText0);
    g.drawText("MINI", 14, logoY, 44, 22, juce::Justification::left);
    g.setColour(BattlePalette::kDeck2);
    g.drawText("SCRATCH", 53, logoY, 82, 22, juce::Justification::left);

    // Subtle dual-deck signature accent underline (Deck 1 Blue -> Deck 2 Amber)
    g.setColour(BattlePalette::kDeck1);
    g.fillRoundedRectangle(14.0f, static_cast<float>(logoY + 21), 54.0f, 2.0f, 1.0f);
    g.setColour(BattlePalette::kDeck2);
    g.fillRoundedRectangle(70.0f, static_cast<float>(logoY + 21), 54.0f, 2.0f, 1.0f);

    // Live hardware connection LED dot beside the right-aligned status readout
    const auto stBounds = statusLabel_.getBounds().toFloat();
    if (! stBounds.isEmpty())
    {
        const bool hwConnected = proc_.getHardwareStatusText().containsIgnoreCase("MixTrack")
                                 && ! proc_.getHardwareStatusText().containsIgnoreCase("Not");
        const auto ledCol = hwConnected ? BattlePalette::kEmerald : BattlePalette::kAmber;
        const float lx = stBounds.getRight() + 7.0f;
        const float ly = stBounds.getCentreY();
        g.setColour(ledCol.withAlpha(0.28f));
        g.fillEllipse(lx - 6.0f, ly - 6.0f, 12.0f, 12.0f);
        g.setColour(ledCol);
        g.fillEllipse(lx - 3.2f, ly - 3.2f, 6.4f, 6.4f);
    }

    // Dark-glass anodized Virtual Crate Ribbon card in Battle View
    if (activeView_ == ActiveView::Battle && ! crateStripBounds_.isEmpty())
    {
        const auto cs = crateStripBounds_.toFloat();
        BattleLookAndFeel::drawAnodizedPanel(g, cs, 8.0f, BattlePalette::kLine.brighter(0.12f));

        // Glowing amber vertical cue strip on the left edge
        g.setColour(BattlePalette::kDeck2);
        g.fillRoundedRectangle(cs.getX() + 2.0f, cs.getY() + 5.0f, 3.0f, cs.getHeight() - 10.0f, 1.5f);
    }
}

void MiniScratchEditor::resized()
{
    auto area = getLocalBounds();
    const int topBarH = steamDeckMode_ ? 50 : 44;
    auto topBar = area.removeFromTop(topBarH).reduced(10, 8);
    topBar.removeFromLeft(126); // Space for MINISCRATCH wordmark

    modeToggleBtn_.setBounds(topBar.removeFromLeft(148));
    topBar.removeFromLeft(5);
    crateViewBtn_.setBounds(topBar.removeFromLeft(116));
    topBar.removeFromLeft(5);
    if (audioCfgBtn_.isVisible())
    {
        audioCfgBtn_.setBounds(topBar.removeFromLeft(58));
        topBar.removeFromLeft(5);
    }
    if (blePairBtn_.isVisible())
    {
        blePairBtn_.setBounds(topBar.removeFromLeft(68));
        topBar.removeFromLeft(5);
    }
    flipBtn_.setBounds(topBar.removeFromLeft(46));
    topBar.removeFromLeft(5);
    recWavBtn_.setBounds(topBar.removeFromLeft(70));
    topBar.removeFromLeft(8);
    if (exitBtn_.isVisible())
    {
        exitBtn_.setBounds(topBar.removeFromRight(58));
        topBar.removeFromRight(6);
    }
    topBar.removeFromRight(16); // Space for live hardware LED dot
    statusLabel_.setBounds(topBar);

    auto body = area.reduced(10);
    if (activeView_ == ActiveView::CrateEditor)
    {
        crateStripBounds_ = {};
        cratePresetView_.setBounds(body);
        return;
    }

    // Live Virtual Crate Browse Ribbon above Battle Decks
    crateStripBounds_ = body.removeFromTop(steamDeckMode_ ? 40 : 32);
    auto strip = crateStripBounds_.reduced(10, 4);
    strip.removeFromLeft(4); // Past the left glowing accent bar
    const int stepBtnW = steamDeckMode_ ? 34 : 28;
    cratePrevBtn_.setBounds(strip.removeFromLeft(stepBtnW));
    strip.removeFromLeft(4);
    crateNextBtn_.setBounds(strip.removeFromLeft(stepBtnW));
    strip.removeFromLeft(8);
    crateLoad2Btn_.setBounds(strip.removeFromRight(76));
    strip.removeFromRight(5);
    crateLoad1Btn_.setBounds(strip.removeFromRight(76));
    strip.removeFromRight(5);
    cratePreviewBtn_.setBounds(strip.removeFromRight(88));
    strip.removeFromRight(8);
    crateStripLabel_.setBounds(strip);
    body.removeFromTop(8);

    // Compact vs Desktop vs Steam Deck (1280x800) layout adaptation
    const int mixerW = std::clamp(body.getWidth() / 5, 224, steamDeckMode_ ? 268 : 254);
    const int deckW = (body.getWidth() - mixerW - 16) / 2;

    deck1Panel_.setBounds(body.removeFromLeft(deckW));
    body.removeFromLeft(8);
    mixerPanel_.setBounds(body.removeFromLeft(mixerW));
    body.removeFromLeft(8);
    deck2Panel_.setBounds(body);
}

void MiniScratchEditor::timerCallback()
{
    refreshTopBarBadges();
    if (activeView_ == ActiveView::CrateEditor)
    {
        cratePresetView_.syncFromProcessor(false);
        return;
    }

    refreshCrateStrip();
    deck1Panel_.syncFromSnapshot(proc_.engine().deck(0).getUiSnapshot(),
                                 proc_.engine().deck(0).getCurrentSampleShared());
    deck2Panel_.syncFromSnapshot(proc_.engine().deck(1).getUiSnapshot(),
                                 proc_.engine().deck(1).getCurrentSampleShared());
    mixerPanel_.repaint();
}

} // namespace miniscratch
