// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../core/io/CrateStore.h"
#include "../plugin/MiniScratchProcessor.h"
#include "BattleLookAndFeel.h"
#include "WaveformDisplayComponent.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>

namespace miniscratch
{

// Interactive Cue-Point Waveform Editor for a DeckPreset:
// Click or drag anywhere on the waveform to place the selected Cue marker (C1..C4).
class PresetCueWaveformEditor : public juce::Component
{
public:
    std::function<void(int cueIdx, double normPos)> onCueMoved;

    void setState(std::shared_ptr<const LoadedSample> sample,
                  const std::array<double, 4>& cues,
                  int selectedCue,
                  int sliceLoopPad)
    {
        sample_ = std::move(sample);
        cues_ = cues;
        selectedCue_ = std::clamp(selectedCue, 0, 3);
        sliceLoopPad_ = sliceLoopPad;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        juce::ColourGradient bgGrad(juce::Colour(0xff05070b), bounds.getTopLeft(),
                                    juce::Colour(0xff0b0f18), bounds.getBottomLeft(), false);
        g.setGradientFill(bgGrad);
        g.fillRoundedRectangle(bounds, 7.0f);

        // Subtle glass upper sheen
        g.setColour(juce::Colours::white.withAlpha(0.03f));
        g.fillRoundedRectangle(bounds.withHeight(bounds.getHeight() * 0.45f), 7.0f);

        const auto inner = bounds.reduced(6.0f, 8.0f);
        const float midY = inner.getCentreY();
        const float halfH = inner.getHeight() * 0.45f;

        // Subtle Serato beat-grid guide ticks
        for (int b = 1; b < 16; ++b)
        {
            const float gx = inner.getX() + (static_cast<float>(b) / 16.0f) * inner.getWidth();
            const bool bar = (b % 4 == 0);
            g.setColour(juce::Colours::white.withAlpha(bar ? 0.11f : 0.04f));
            g.drawVerticalLine(static_cast<int>(gx), inner.getY(), inner.getBottom());
        }

        if (sample_ != nullptr)
        {
            const float binW = inner.getWidth() / static_cast<float>(LoadedSample::kOverviewBins);
            for (size_t i = 0; i < LoadedSample::kOverviewBins; ++i)
            {
                const float amp = sample_->peakAmp[i];
                if (amp < 0.002f)
                    continue;
                const float h = std::max(2.0f, amp * halfH);
                const float x = inner.getX() + static_cast<float>(i) * binW;
                const auto col = WaveformDisplayComponent::seratoRgbForEnergy(sample_->highEnergy[i]);
                g.setColour(col.withAlpha(0.90f));
                g.fillRect(x, midY - h, std::max(1.25f, binW - 0.35f), h * 2.0f);
            }
        }

        g.setColour(juce::Colours::white.withAlpha(0.09f));
        g.drawHorizontalLine(static_cast<int>(midY), inner.getX(), inner.getRight());

        // Highlight initial slice loop band if enabled
        if (sliceLoopPad_ >= 0 && sliceLoopPad_ < 4 && cues_[static_cast<size_t>(sliceLoopPad_)] >= 0.0)
        {
            const double startN = cues_[static_cast<size_t>(sliceLoopPad_)];
            double endN = 1.0;
            for (double c : cues_)
            {
                if (c > startN + 1e-3 && c < endN)
                    endN = c;
            }
            const float lx0 = inner.getX() + static_cast<float>(startN) * inner.getWidth();
            const float lx1 = inner.getX() + static_cast<float>(endN) * inner.getWidth();
            const float lw = std::max(2.0f, lx1 - lx0);
            g.setColour(BattlePalette::kEmerald.withAlpha(0.20f));
            g.fillRect(lx0, inner.getY(), lw, inner.getHeight());
            g.setColour(BattlePalette::kEmerald.withAlpha(0.85f));
            g.fillRect(lx0, inner.getY(), lw, 2.5f);
            g.fillRect(lx0, inner.getBottom() - 2.5f, lw, 2.5f);
        }

        const std::array<juce::Colour, 4> cols {
            BattlePalette::kDeck2, BattlePalette::kDeck1, BattlePalette::kEmerald, BattlePalette::kMagenta
        };
        for (int i = 0; i < 4; ++i)
        {
            const double pos = cues_[static_cast<size_t>(i)];
            if (pos < 0.0)
                continue;
            const float cx = inner.getX() + static_cast<float>(std::clamp(pos, 0.0, 1.0)) * inner.getWidth();
            const bool active = (i == selectedCue_);
            const auto col = cols[static_cast<size_t>(i)];
            if (active)
            {
                g.setColour(col.withAlpha(0.26f));
                g.fillRect(cx - 3.5f, inner.getY(), 7.0f, inner.getHeight());
            }
            g.setColour(col);
            g.fillRect(cx - (active ? 1.25f : 0.75f), inner.getY(), active ? 2.5f : 1.5f, inner.getHeight());
            g.fillRoundedRectangle(cx - 9.0f, inner.getY() - 3.0f, 18.0f, 12.5f, 3.0f);
            g.setColour(juce::Colours::black);
            g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
            g.drawText("C" + juce::String(i + 1),
                       static_cast<int>(cx - 9.0f), static_cast<int>(inner.getY() - 3.0f), 18, 12,
                       juce::Justification::centred);
        }

        g.setColour(BattlePalette::kLine.brighter(0.12f));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 7.0f, 1.0f);
    }

    void mouseDown(const juce::MouseEvent& e) override { updateCueAt(e.position.x); }
    void mouseDrag(const juce::MouseEvent& e) override { updateCueAt(e.position.x); }

private:
    void updateCueAt(float x)
    {
        const double norm = std::clamp(
            static_cast<double>(x - 6.0f) / std::max(1.0, static_cast<double>(getWidth() - 12)),
            0.0, 0.995);
        cues_[static_cast<size_t>(selectedCue_)] = norm;
        if (onCueMoved)
            onCueMoved(selectedCue_, norm);
        repaint();
    }

    std::shared_ptr<const LoadedSample> sample_;
    std::array<double, 4> cues_ { 0.0, 0.25, 0.5, 0.75 };
    int selectedCue_ { 0 };
    int sliceLoopPad_ { -1 };
};

// Complete Virtual Crate Manager & Per-Deck Preset Editor View.
// Left pane: ordered Virtual Crate queue (synced live with MixTrack Go Browse wheel).
// Right pane: full per-deck configuration editor (audio, C1-C4 cue points, pad labels,
//             pitch/octave/snap/scale/polarity, vinyl/tape-stop, filter/level/stems/synth).
class CrateAndPresetView : public juce::Component,
                           private juce::ListBoxModel
{
public:
    explicit CrateAndPresetView(MiniScratchProcessor& processor)
        : proc_(processor)
    {
        // --- Left Pane: Virtual Crate Queue ---
        crateHeader_.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        crateHeader_.setColour(juce::Label::textColourId, BattlePalette::kAmber);
        addAndMakeVisible(crateHeader_);

        crateFileHint_.setFont(juce::FontOptions(9.5f));
        crateFileHint_.setColour(juce::Label::textColourId, BattlePalette::kText2);
        addAndMakeVisible(crateFileHint_);

        auto setupBtn = [&](juce::TextButton& b, const juce::String& text, const juce::String& accent) {
            b.setButtonText(text);
            b.getProperties().set("accent", accent);
            addAndMakeVisible(b);
        };

        setupBtn(newCrateBtn_, "NEW", "ff1ea7ff");
        newCrateBtn_.onClick = [this] {
            CrateProject fresh = CrateStore::createDefaultStarterCrate();
            fresh.name = "New Battle Crate";
            proc_.setCrateProject(std::move(fresh), {}, false);
            syncFromProcessor(true);
        };

        setupBtn(openCrateBtn_, "OPEN", "ff1ea7ff");
        openCrateBtn_.onClick = [this] {
            fileChooser_ = std::make_unique<juce::FileChooser>(
                "Open MiniScratch Virtual Crate (*.mscratch.json)",
                ConfigStore::getDefaultUserDataDir(),
                "*.mscratch.json;*.json");
            fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                      [this](const juce::FileChooser& fc) {
                                          const auto f = fc.getResult();
                                          if (f.existsAsFile())
                                          {
                                              (void) proc_.openCrateFile(f);
                                              syncFromProcessor(true);
                                          }
                                      });
        };

        auto launchSaveAs = [this] {
            fileChooser_ = std::make_unique<juce::FileChooser>(
                "Save MiniScratch Virtual Crate (*.mscratch.json)",
                proc_.getCrateFile().exists() ? proc_.getCrateFile()
                                              : ConfigStore::getDefaultUserDataDir().getChildFile("my_crate.mscratch.json"),
                "*.mscratch.json");
            fileChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                          | juce::FileBrowserComponent::warnAboutOverwriting,
                                      [this](const juce::FileChooser& fc) {
                                          auto f = fc.getResult();
                                          if (f != juce::File {})
                                          {
                                              if (! f.getFileName().endsWithIgnoreCase(".mscratch.json"))
                                                  f = f.withFileExtension(".mscratch.json");
                                              (void) proc_.saveCrateFile(f);
                                              syncFromProcessor(true);
                                          }
                                      });
        };

        setupBtn(saveNowBtn_, "SAVE", "ff20f08b");
        saveNowBtn_.setTooltip("Save whole crate (presets + Main Shared Mixer/Crossfader config) to active file");
        saveNowBtn_.onClick = [this, launchSaveAs] {
            if (proc_.getCrateFile() != juce::File {})
            {
                (void) proc_.saveCrateFile();
                syncFromProcessor(true);
            }
            else
            {
                launchSaveAs();
            }
        };

        setupBtn(saveCrateBtn_, "SAVE AS", "ff20f08b");
        saveCrateBtn_.setTooltip("Save whole crate (presets + Main Shared Mixer/Crossfader config) to a new file");
        saveCrateBtn_.onClick = launchSaveAs;

        setupBtn(addPresetBtn_, "+ NEW", "ff10e88a");
        addPresetBtn_.onClick = [this] {
            DeckPreset fresh {};
            const int nextNum = static_cast<int>(cachedCrate_.presets.size()) + 1;
            fresh.id = "preset-" + juce::String::toHexString(juce::Time::currentTimeMillis());
            fresh.name = juce::String(nextNum).paddedLeft('0', 2) + " - New Scratch Preset";
            (void) proc_.addOrUpdatePreset(fresh, -1);
            syncFromProcessor(true);
        };

        setupBtn(capD1Btn_, "CAP D1", "ff1ea7ff");
        capD1Btn_.onClick = [this] {
            const int n = static_cast<int>(cachedCrate_.presets.size()) + 1;
            (void) proc_.captureDeckAsPreset(0, juce::String(n).paddedLeft('0', 2) + " - Deck 1 Capture");
            syncFromProcessor(true);
        };

        setupBtn(capD2Btn_, "CAP D2", "ffff6e1a");
        capD2Btn_.onClick = [this] {
            const int n = static_cast<int>(cachedCrate_.presets.size()) + 1;
            (void) proc_.captureDeckAsPreset(1, juce::String(n).paddedLeft('0', 2) + " - Deck 2 Capture");
            syncFromProcessor(true);
        };

        setupBtn(moveUpBtn_, "UP", "ff69778f");
        moveUpBtn_.onClick = [this] {
            const int sel = proc_.getSelectedCrateIndex();
            if (proc_.movePreset(sel, sel - 1))
                syncFromProcessor(true);
        };

        setupBtn(moveDownBtn_, "DN", "ff69778f");
        moveDownBtn_.onClick = [this] {
            const int sel = proc_.getSelectedCrateIndex();
            if (proc_.movePreset(sel, sel + 1))
                syncFromProcessor(true);
        };

        setupBtn(delPresetBtn_, "DEL", "ffff2e55");
        delPresetBtn_.onClick = [this] {
            if (proc_.deletePresetAt(proc_.getSelectedCrateIndex()))
                syncFromProcessor(true);
        };

        crateList_.setModel(this);
        crateList_.setRowHeight(32);
        crateList_.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff070a10));
        crateList_.setColour(juce::ListBox::outlineColourId, BattlePalette::kLine);
        crateList_.setOutlineThickness(1);
        addAndMakeVisible(crateList_);

        setupBtn(previewBtn_, "PREVIEW (BROWSE PUSH)", "ff20f08b");
        previewBtn_.onClick = [this] { proc_.togglePreviewSelectedPreset(); };

        setupBtn(loadD1Btn_, "LOAD D1", "ff1ea7ff");
        loadD1Btn_.onClick = [this] { (void) proc_.loadSelectedPresetToDeck(0); };

        setupBtn(loadD2Btn_, "LOAD D2", "ffff6e1a");
        loadD2Btn_.onClick = [this] { (void) proc_.loadSelectedPresetToDeck(1); };

        // --- Right Pane: Per-Deck Preset Editor ---
        editorTitle_.setText(juce::String::fromUTF8("DECK PRESET EDITOR  \xe2\x80\xa2  PER-DECK CONFIGURATION & CUE POINTS"), juce::dontSendNotification);
        editorTitle_.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        editorTitle_.setColour(juce::Label::textColourId, BattlePalette::kDeck1);
        addAndMakeVisible(editorTitle_);

        auto setupFieldLabel = [&](juce::Label& l, const juce::String& t, juce::Colour c = BattlePalette::kText1) {
            l.setText(t, juce::dontSendNotification);
            l.setFont(juce::FontOptions(10.0f, juce::Font::bold));
            l.setColour(juce::Label::textColourId, c);
            addAndMakeVisible(l);
        };
        auto setupEditor = [&](juce::TextEditor& ed) {
            ed.setColour(juce::TextEditor::backgroundColourId, BattlePalette::kBg2);
            ed.setColour(juce::TextEditor::outlineColourId, BattlePalette::kLine);
            ed.setColour(juce::TextEditor::textColourId, BattlePalette::kText0);
            addAndMakeVisible(ed);
        };
        auto setupSmallSlider = [&](juce::Slider& s, double minV, double maxV, double step, const juce::String& suffix) {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 18);
            s.setRange(minV, maxV, step);
            s.setTextValueSuffix(suffix);
            addAndMakeVisible(s);
        };

        setupFieldLabel(nameLbl_, "NAME");
        setupEditor(nameEdit_);
        setupFieldLabel(bpmLbl_, "BPM");
        setupSmallSlider(bpmSlider_, 40.0, 220.0, 0.5, "");

        setupFieldLabel(sourceLbl_, "AUDIO");
        audioKindBox_.addItemList(juce::StringArray { "Audio File / Stems", "Built-in Scratch", "Built-in 4-Stem Looper" }, 1);
        audioKindBox_.onChange = [this] {
            editingPreset_.audioKind = static_cast<PresetAudioKind>(std::clamp(audioKindBox_.getSelectedId() - 1, 0, 2));
            refreshPresetWaveform();
        };
        addAndMakeVisible(audioKindBox_);

        setupBtn(pickAudioBtn_, "CHOOSE FILE...", "ffff6b00");
        pickAudioBtn_.onClick = [this] {
            fileChooser_ = std::make_unique<juce::FileChooser>(
                "Choose Scratch Sample / Beat / Stems Folder",
                juce::File::getSpecialLocation(juce::File::userMusicDirectory),
                "*.wav;*.mp3;*.flac;*.aiff;*.aif;*.ogg");
            fileChooser_->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                    | juce::FileBrowserComponent::canSelectDirectories,
                [this](const juce::FileChooser& fc) {
                    const auto res = fc.getResult();
                    if (res.exists())
                    {
                        const auto crateDir = proc_.getCrateFile().exists()
                                                  ? proc_.getCrateFile().getParentDirectory()
                                                  : ConfigStore::getDefaultUserDataDir();
                        editingPreset_.audioKind = PresetAudioKind::File;
                        editingPreset_.audioPath = CrateStore::makePortableAudioPath(res, crateDir);
                        audioKindBox_.setSelectedId(1, juce::dontSendNotification);
                        audioPathLabel_.setText(editingPreset_.audioPath, juce::dontSendNotification);
                        refreshPresetWaveform();
                    }
                });
        };

        audioPathLabel_.setFont(juce::FontOptions(10.0f));
        audioPathLabel_.setColour(juce::Label::textColourId, BattlePalette::kText2);
        addAndMakeVisible(audioPathLabel_);

        // Interactive Cue Waveform Editor
        cueWave_.onCueMoved = [this](int idx, double norm) {
            editingPreset_.hotCues[static_cast<size_t>(idx)] = norm;
            if (idx == 0)
                editingPreset_.tempCueNorm = norm;
            cuePosLabels_[static_cast<size_t>(idx)].setText(
                juce::String(norm * 100.0, 1) + "%", juce::dontSendNotification);
        };
        addAndMakeVisible(cueWave_);

        const std::array<const char*, 4> cueAccents { "ffff6e1a", "ff1ea7ff", "ff20f08b", "ffff2e55" };
        for (int i = 0; i < 4; ++i)
        {
            auto& selBtn = cueSelectBtns_[static_cast<size_t>(i)];
            setupBtn(selBtn, "SET C" + juce::String(i + 1), cueAccents[static_cast<size_t>(i)]);
            selBtn.getProperties().set("pad", true);
            selBtn.setClickingTogglesState(false);
            selBtn.onClick = [this, i] {
                selectedCueIdx_ = i;
                updateCueSelectionHighlight();
            };

            setupEditor(padLabelEdits_[static_cast<size_t>(i)]);
            cuePosLabels_[static_cast<size_t>(i)].setFont(juce::FontOptions(9.5f));
            cuePosLabels_[static_cast<size_t>(i)].setColour(juce::Label::textColourId, BattlePalette::kText2);
            cuePosLabels_[static_cast<size_t>(i)].setJustificationType(juce::Justification::centred);
            addAndMakeVisible(cuePosLabels_[static_cast<size_t>(i)]);
        }

        setupFieldLabel(sliceLoopLbl_, "SLICE LOOP");
        sliceLoopBox_.addItemList(juce::StringArray { "Off", "Pad 1", "Pad 2", "Pad 3", "Pad 4" }, 1);
        sliceLoopBox_.onChange = [this] {
            editingPreset_.initialSliceLoopPad = sliceLoopBox_.getSelectedId() - 2; // 1 -> -1, 2..5 -> 0..3
            cueWave_.setState(previewSample_, editingPreset_.hotCues, selectedCueIdx_, editingPreset_.initialSliceLoopPad);
        };
        addAndMakeVisible(sliceLoopBox_);

        loopTrackBtn_.setButtonText("LOOP TRACK");
        loopTrackBtn_.setClickingTogglesState(true);
        loopTrackBtn_.getProperties().set("accent", "ff10e88a");
        addAndMakeVisible(loopTrackBtn_);

        // Pitch section
        setupFieldLabel(pitchLbl_, "PITCH", BattlePalette::kCyan);
        pitchModeBox_.addItemList(juce::StringArray { "% Mode", "Octave Mode" }, 1);
        pitchModeBox_.onChange = [this] { updatePitchEditorEnabled(); };
        addAndMakeVisible(pitchModeBox_);

        const juce::String pm(juce::CharPointer_UTF8("\xc2\xb1"));
        pctRangeBox_.addItemList(
            juce::StringArray { pm + "6%", pm + "8%", pm + "10%", pm + "16%", pm + "25%", pm + "50%", pm + "100%" }, 1);
        addAndMakeVisible(pctRangeBox_);

        octRangeBox_.addItemList(
            juce::StringArray { pm + "1 Oct", pm + "2 Oct", pm + "3 Oct", pm + "4 Oct", pm + "5 Oct", pm + "6 Oct" }, 1);
        addAndMakeVisible(octRangeBox_);

        pitchSnapBtn_.setButtonText("PITCH SNAP");
        pitchSnapBtn_.setClickingTogglesState(true);
        pitchSnapBtn_.getProperties().set("accent", "ff10e88a");
        pitchSnapBtn_.onClick = [this] { updatePitchEditorEnabled(); };
        addAndMakeVisible(pitchSnapBtn_);

        juce::StringArray scaleItems;
        for (const char* s : PitchQuantizer::kScaleNames)
            scaleItems.add(s);
        scaleBox_.addItemList(scaleItems, 1);
        addAndMakeVisible(scaleBox_);

        pitchInvBtn_.setButtonText("INV +/-");
        pitchInvBtn_.setClickingTogglesState(true);
        pitchInvBtn_.getProperties().set("accent", "ff00e5ff");
        addAndMakeVisible(pitchInvBtn_);

        // Vinyl & Mixer section
        setupFieldLabel(slipLbl_, "SLIPMAT");
        setupSmallSlider(slipSlider_, 0.0, 1.0, 0.01, "");
        setupFieldLabel(brakeLbl_, "STOP");
        setupSmallSlider(brakeSlider_, 0.02, 4.0, 0.01, " s");
        setupFieldLabel(lvlLbl_, "LEVEL");
        setupSmallSlider(lvlSlider_, 0.0, 1.0, 0.01, "");
        setupFieldLabel(filtLbl_, "FILTER");
        setupSmallSlider(filtSlider_, -1.0, 1.0, 0.01, "");

        jogRevBtn_.setButtonText("JOG REV");
        jogRevBtn_.setClickingTogglesState(true);
        jogRevBtn_.getProperties().set("accent", "ffff2a85");
        addAndMakeVisible(jogRevBtn_);

        lowEqBtn_.setButtonText("LOW EQ");
        lowEqBtn_.setClickingTogglesState(true);
        lowEqBtn_.getProperties().set("accent", "ff00e5ff");
        addAndMakeVisible(lowEqBtn_);

        xfaderRouteBtn_.setButtonText("XFADE");
        xfaderRouteBtn_.setClickingTogglesState(true);
        xfaderRouteBtn_.getProperties().set("accent", "ffff6e1a");
        xfaderRouteBtn_.setTooltip("XFADE = routed to crossfader | THRU = passthrough (always audible)");
        xfaderRouteBtn_.onClick = [this] {
            xfaderRouteBtn_.setButtonText(xfaderRouteBtn_.getToggleState() ? "XFADE" : "THRU");
        };
        addAndMakeVisible(xfaderRouteBtn_);

        setupFieldLabel(bankLbl_, "PAD BANK");
        padBankBox_.addItemList(juce::StringArray { "Hot Cues", "Loops GO", "Pad FX", "Pitch Synth", "Stems" }, 1);
        addAndMakeVisible(padBankBox_);

        const std::array<const char*, 4> stNames { "VOC", "DRM", "BAS", "MEL" };
        for (int i = 0; i < 4; ++i)
        {
            auto& b = stemOnBtns_[static_cast<size_t>(i)];
            b.setButtonText(stNames[static_cast<size_t>(i)]);
            b.setClickingTogglesState(true);
            b.getProperties().set("accent", "ff10e88a");
            addAndMakeVisible(b);
        }

        setupBtn(applySaveBtn_, "SAVE PRESET", "ff20f08b");
        applySaveBtn_.onClick = [this] { commitEditorToCrate(-1); };

        setupBtn(applyLoad1Btn_, "SAVE & LOAD D1", "ff1ea7ff");
        applyLoad1Btn_.onClick = [this] { commitEditorToCrate(0); };

        setupBtn(applyLoad2Btn_, "SAVE & LOAD D2", "ffff6e1a");
        applyLoad2Btn_.onClick = [this] { commitEditorToCrate(1); };

        syncFromProcessor(true);
    }

    void syncFromProcessor(bool forceReloadForm = false)
    {
        const uint32_t rev = proc_.getCrateRevision();
        if (! forceReloadForm && rev == lastRevision_)
        {
            const bool prevOn = proc_.engine().isPreviewPlaying();
            previewBtn_.setToggleState(prevOn, juce::dontSendNotification);
            previewBtn_.setButtonText(prevOn ? "STOP PREVIEW" : "PREVIEW (BROWSE PUSH)");
            return;
        }

        lastRevision_ = rev;
        cachedCrate_ = proc_.getCrateSnapshot();
        crateHeader_.setText("VIRTUAL CRATE: " + cachedCrate_.name
                                 + " (" + juce::String(cachedCrate_.presets.size()) + ")",
                             juce::dontSendNotification);
        const auto curFile = proc_.getCrateFile();
        crateFileHint_.setText((curFile != juce::File {} ? curFile.getFileName() : "Unsaved Crate")
                                   + juce::String::fromUTF8("  \xe2\x80\xa2  Saves presets + Main Mixer config"),
                               juce::dontSendNotification);
        crateList_.updateContent();
        if (! cachedCrate_.presets.empty())
        {
            const int sel = std::clamp(cachedCrate_.selectedIndex, 0, static_cast<int>(cachedCrate_.presets.size()) - 1);
            crateList_.selectRow(sel, false, true);
            loadPresetIntoForm(cachedCrate_.presets[static_cast<size_t>(sel)]);
        }
        crateList_.repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(BattlePalette::kBg0);
        auto r = getLocalBounds().reduced(8);
        const int leftW = std::clamp(r.getWidth() / 3, 250, 330);
        auto left = r.removeFromLeft(leftW).toFloat();
        r.removeFromLeft(8);
        auto right = r.toFloat();

        BattleLookAndFeel::drawAnodizedPanel(g, left, 10.0f, BattlePalette::kDeck2.withAlpha(0.38f));
        BattleLookAndFeel::drawAnodizedPanel(g, right, 10.0f, BattlePalette::kDeck1.withAlpha(0.38f));

        // Signature top identity stripes
        g.setColour(BattlePalette::kDeck2);
        g.fillRoundedRectangle(left.getX() + 14.0f, left.getY() + 1.0f,
                               std::max(24.0f, left.getWidth() - 28.0f), 3.0f, 1.5f);
        g.setColour(BattlePalette::kDeck1);
        g.fillRoundedRectangle(right.getX() + 14.0f, right.getY() + 1.0f,
                               std::max(24.0f, right.getWidth() - 28.0f), 3.0f, 1.5f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(8);
        const int leftW = std::clamp(r.getWidth() / 3, 250, 330);
        auto left = r.removeFromLeft(leftW).reduced(10);
        r.removeFromLeft(8);
        auto right = r.reduced(10);

        // --- Left Pane Layout ---
        crateHeader_.setBounds(left.removeFromTop(18));
        crateFileHint_.setBounds(left.removeFromTop(14));
        left.removeFromTop(4);

        auto fileRow = left.removeFromTop(24);
        const int fw = (fileRow.getWidth() - 12) / 4;
        newCrateBtn_.setBounds(fileRow.removeFromLeft(fw)); fileRow.removeFromLeft(4);
        openCrateBtn_.setBounds(fileRow.removeFromLeft(fw)); fileRow.removeFromLeft(4);
        saveNowBtn_.setBounds(fileRow.removeFromLeft(fw)); fileRow.removeFromLeft(4);
        saveCrateBtn_.setBounds(fileRow);
        left.removeFromTop(4);

        auto editRow = left.removeFromTop(24);
        const int ew = (editRow.getWidth() - 20) / 6;
        addPresetBtn_.setBounds(editRow.removeFromLeft(ew + 4)); editRow.removeFromLeft(3);
        capD1Btn_.setBounds(editRow.removeFromLeft(ew + 4)); editRow.removeFromLeft(3);
        capD2Btn_.setBounds(editRow.removeFromLeft(ew + 4)); editRow.removeFromLeft(3);
        moveUpBtn_.setBounds(editRow.removeFromLeft(ew - 4)); editRow.removeFromLeft(3);
        moveDownBtn_.setBounds(editRow.removeFromLeft(ew - 4)); editRow.removeFromLeft(3);
        delPresetBtn_.setBounds(editRow);
        left.removeFromTop(6);

        auto bottomLoad = left.removeFromBottom(28);
        const int lw = (bottomLoad.getWidth() - 6) / 2;
        loadD1Btn_.setBounds(bottomLoad.removeFromLeft(lw));
        bottomLoad.removeFromLeft(6);
        loadD2Btn_.setBounds(bottomLoad);
        left.removeFromBottom(5);
        previewBtn_.setBounds(left.removeFromBottom(26));
        left.removeFromBottom(6);
        crateList_.setBounds(left);

        // --- Right Pane Layout ---
        editorTitle_.setBounds(right.removeFromTop(20));
        right.removeFromTop(4);

        auto row1 = right.removeFromTop(24);
        nameLbl_.setBounds(row1.removeFromLeft(44));
        auto bpmArea = row1.removeFromRight(175);
        bpmLbl_.setBounds(bpmArea.removeFromLeft(34));
        bpmSlider_.setBounds(bpmArea);
        row1.removeFromRight(8);
        nameEdit_.setBounds(row1);
        right.removeFromTop(5);

        auto row2 = right.removeFromTop(24);
        sourceLbl_.setBounds(row2.removeFromLeft(44));
        audioKindBox_.setBounds(row2.removeFromLeft(155));
        row2.removeFromLeft(6);
        pickAudioBtn_.setBounds(row2.removeFromLeft(105));
        row2.removeFromLeft(6);
        audioPathLabel_.setBounds(row2);
        right.removeFromTop(6);

        // Waveform Cue Editor + C1..C4 selectors & custom pad labels
        cueWave_.setBounds(right.removeFromTop(74));
        right.removeFromTop(4);

        auto cueRow = right.removeFromTop(22);
        const int cw = (cueRow.getWidth() - 12) / 4;
        for (int i = 0; i < 4; ++i)
        {
            auto cell = cueRow.removeFromLeft(cw);
            cueSelectBtns_[static_cast<size_t>(i)].setBounds(cell.removeFromLeft(56));
            cuePosLabels_[static_cast<size_t>(i)].setBounds(cell);
            cueRow.removeFromLeft(4);
        }
        right.removeFromTop(4);

        auto lblRow = right.removeFromTop(22);
        for (int i = 0; i < 4; ++i)
        {
            padLabelEdits_[static_cast<size_t>(i)].setBounds(lblRow.removeFromLeft(cw));
            lblRow.removeFromLeft(4);
        }
        right.removeFromTop(5);

        auto loopRow = right.removeFromTop(22);
        sliceLoopLbl_.setBounds(loopRow.removeFromLeft(68));
        sliceLoopBox_.setBounds(loopRow.removeFromLeft(95));
        loopRow.removeFromLeft(8);
        loopTrackBtn_.setBounds(loopRow.removeFromLeft(90));
        loopRow.removeFromLeft(8);
        bankLbl_.setBounds(loopRow.removeFromLeft(60));
        padBankBox_.setBounds(loopRow.removeFromLeft(110));
        right.removeFromTop(6);

        // Pitch configuration row
        auto pitchRow = right.removeFromTop(24);
        pitchLbl_.setBounds(pitchRow.removeFromLeft(44));
        pitchModeBox_.setBounds(pitchRow.removeFromLeft(92));
        pitchRow.removeFromLeft(4);
        pctRangeBox_.setBounds(pitchRow.removeFromLeft(72));
        pitchRow.removeFromLeft(4);
        octRangeBox_.setBounds(pitchRow.removeFromLeft(72));
        pitchRow.removeFromLeft(4);
        pitchSnapBtn_.setBounds(pitchRow.removeFromLeft(78));
        pitchRow.removeFromLeft(4);
        pitchInvBtn_.setBounds(pitchRow.removeFromRight(62));
        pitchRow.removeFromRight(4);
        scaleBox_.setBounds(pitchRow);
        right.removeFromTop(6);

        // Vinyl & Mixer rows (2x2 grid)
        auto vmRow1 = right.removeFromTop(22);
        const int halfW = (vmRow1.getWidth() - 12) / 2;
        auto slipArea = vmRow1.removeFromLeft(halfW);
        slipLbl_.setBounds(slipArea.removeFromLeft(52));
        slipSlider_.setBounds(slipArea);
        vmRow1.removeFromLeft(12);
        brakeLbl_.setBounds(vmRow1.removeFromLeft(44));
        brakeSlider_.setBounds(vmRow1);
        right.removeFromTop(4);

        auto vmRow2 = right.removeFromTop(22);
        auto lvlArea = vmRow2.removeFromLeft(halfW);
        lvlLbl_.setBounds(lvlArea.removeFromLeft(52));
        lvlSlider_.setBounds(lvlArea);
        vmRow2.removeFromLeft(12);
        filtLbl_.setBounds(vmRow2.removeFromLeft(44));
        filtSlider_.setBounds(vmRow2);
        right.removeFromTop(6);

        // Flags + Stems row
        auto flagRow = right.removeFromTop(24);
        xfaderRouteBtn_.setBounds(flagRow.removeFromLeft(60)); flagRow.removeFromLeft(5);
        jogRevBtn_.setBounds(flagRow.removeFromLeft(66)); flagRow.removeFromLeft(5);
        lowEqBtn_.setBounds(flagRow.removeFromLeft(62)); flagRow.removeFromLeft(8);
        const int sw = std::min(64, (flagRow.getWidth() - 12) / 4);
        for (int i = 0; i < 4; ++i)
        {
            stemOnBtns_[static_cast<size_t>(i)].setBounds(flagRow.removeFromLeft(sw));
            flagRow.removeFromLeft(4);
        }

        // Bottom Save / Load Bar
        auto saveRow = right.removeFromBottom(28);
        const int bw = (saveRow.getWidth() - 12) / 3;
        applySaveBtn_.setBounds(saveRow.removeFromLeft(bw)); saveRow.removeFromLeft(6);
        applyLoad1Btn_.setBounds(saveRow.removeFromLeft(bw)); saveRow.removeFromLeft(6);
        applyLoad2Btn_.setBounds(saveRow);
    }

private:
    // juce::ListBoxModel
    int getNumRows() override { return static_cast<int>(cachedCrate_.presets.size()); }

    void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override
    {
        if (rowNumber < 0 || static_cast<size_t>(rowNumber) >= cachedCrate_.presets.size())
            return;

        const auto& p = cachedCrate_.presets[static_cast<size_t>(rowNumber)];
        if (rowIsSelected)
        {
            juce::ColourGradient selGrad(BattlePalette::kDeck2.withAlpha(0.28f), 0.0f, 0.0f,
                                         BattlePalette::kDeck2.withAlpha(0.10f), static_cast<float>(width), 0.0f, false);
            g.setGradientFill(selGrad);
            g.fillRoundedRectangle(2.0f, 1.5f, static_cast<float>(width - 4), static_cast<float>(height - 3), 5.0f);
            g.setColour(BattlePalette::kDeck2);
            g.fillRoundedRectangle(3.0f, 4.0f, 3.0f, static_cast<float>(height - 8), 1.5f);
            g.setColour(BattlePalette::kDeck2.withAlpha(0.65f));
            g.drawRoundedRectangle(2.0f, 1.5f, static_cast<float>(width - 4), static_cast<float>(height - 3), 5.0f, 1.0f);
        }
        else if ((rowNumber % 2) == 1)
        {
            g.setColour(juce::Colours::white.withAlpha(0.025f));
            g.fillRect(0, 0, width, height);
        }

        const juce::String badge = (p.pitchMode == PitchMode::Octave)
                                       ? ("OCT " + juce::String(p.pitchOctaveRange)
                                          + (p.pitchSnapEnabled ? (" " + CrateStore::pitchScaleToString(p.pitchScale)) : ""))
                                       : (juce::String(static_cast<int>(std::lround(p.pitchRangePercent))) + "%");
        g.setColour(rowIsSelected ? BattlePalette::kText0 : BattlePalette::kText1);
        g.setFont(juce::FontOptions(11.0f, rowIsSelected ? juce::Font::bold : juce::Font::plain));
        g.drawText(p.name, 11, 2, width - 98, height - 4, juce::Justification::centredLeft, true);

        const auto badgeCol = (p.pitchMode == PitchMode::Octave) ? BattlePalette::kEmerald : BattlePalette::kDeck1;
        g.setColour(badgeCol.withAlpha(rowIsSelected ? 0.22f : 0.12f));
        g.fillRoundedRectangle(static_cast<float>(width - 84), 6.0f, 76.0f, static_cast<float>(height - 12), 4.0f);
        g.setColour(badgeCol);
        g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
        g.drawText(badge, width - 84, 2, 76, height - 4, juce::Justification::centred, true);
    }

    void selectedRowsChanged(int lastRowSelected) override
    {
        if (lastRowSelected >= 0 && static_cast<size_t>(lastRowSelected) < cachedCrate_.presets.size())
        {
            proc_.selectCrateIndex(lastRowSelected);
            loadPresetIntoForm(cachedCrate_.presets[static_cast<size_t>(lastRowSelected)]);
        }
    }

    void loadPresetIntoForm(const DeckPreset& p)
    {
        editingPreset_ = p;
        nameEdit_.setText(p.name, false);
        bpmSlider_.setValue(p.bpm, juce::dontSendNotification);
        audioKindBox_.setSelectedId(static_cast<int>(p.audioKind) + 1, juce::dontSendNotification);
        audioPathLabel_.setText(p.audioPath.isNotEmpty() ? p.audioPath : "(Built-in generator)", juce::dontSendNotification);

        for (size_t i = 0; i < 4; ++i)
        {
            padLabelEdits_[i].setText(p.padLabels[i], false);
            cuePosLabels_[i].setText(
                p.hotCues[i] >= 0.0 ? (juce::String(p.hotCues[i] * 100.0, 1) + "%") : "--",
                juce::dontSendNotification);
            stemOnBtns_[i].setToggleState(! p.stemMuted[i], juce::dontSendNotification);
        }
        sliceLoopBox_.setSelectedId(p.initialSliceLoopPad + 2, juce::dontSendNotification);
        loopTrackBtn_.setToggleState(p.loopWholeTrack, juce::dontSendNotification);

        pitchModeBox_.setSelectedId(p.pitchMode == PitchMode::Octave ? 2 : 1, juce::dontSendNotification);
        pctRangeBox_.setSelectedId(MiniScratchProcessor::pitchRangeIndexForPercent(p.pitchRangePercent) + 1,
                                   juce::dontSendNotification);
        octRangeBox_.setSelectedId(std::clamp(p.pitchOctaveRange, 1, 6), juce::dontSendNotification);
        pitchSnapBtn_.setToggleState(p.pitchSnapEnabled, juce::dontSendNotification);
        scaleBox_.setSelectedId(static_cast<int>(p.pitchScale) + 1, juce::dontSendNotification);
        pitchInvBtn_.setToggleState(p.pitchPolarityInverted, juce::dontSendNotification);

        slipSlider_.setValue(p.slipmatTightness, juce::dontSendNotification);
        brakeSlider_.setValue(p.brakeTimeSec, juce::dontSendNotification);
        lvlSlider_.setValue(p.channelLevel, juce::dontSendNotification);
        filtSlider_.setValue(p.filterKnob, juce::dontSendNotification);
        jogRevBtn_.setToggleState(p.jogReverse, juce::dontSendNotification);
        lowEqBtn_.setToggleState(p.lowEqMode, juce::dontSendNotification);
        xfaderRouteBtn_.setToggleState(p.routeToCrossfader, juce::dontSendNotification);
        xfaderRouteBtn_.setButtonText(p.routeToCrossfader ? "XFADE" : "THRU");
        padBankBox_.setSelectedId(static_cast<int>(p.defaultPadBank) + 1, juce::dontSendNotification);

        updatePitchEditorEnabled();
        updateCueSelectionHighlight();
        refreshPresetWaveform();
    }

    void updatePitchEditorEnabled()
    {
        const bool isOct = (pitchModeBox_.getSelectedId() == 2);
        const bool isSnap = pitchSnapBtn_.getToggleState();
        pctRangeBox_.setEnabled(! isOct);
        octRangeBox_.setEnabled(isOct);
        pitchSnapBtn_.setEnabled(isOct);
        scaleBox_.setEnabled(isOct && isSnap);
    }

    void updateCueSelectionHighlight()
    {
        for (int i = 0; i < 4; ++i)
            cueSelectBtns_[static_cast<size_t>(i)].setToggleState(i == selectedCueIdx_, juce::dontSendNotification);
        cueWave_.setState(previewSample_, editingPreset_.hotCues, selectedCueIdx_, editingPreset_.initialSliceLoopPad);
    }

    void refreshPresetWaveform()
    {
        previewSample_ = proc_.resolvePresetSampleForUi(editingPreset_);
        cueWave_.setState(previewSample_, editingPreset_.hotCues, selectedCueIdx_, editingPreset_.initialSliceLoopPad);
    }

    void commitEditorToCrate(int alsoLoadDeck)
    {
        editingPreset_.name = nameEdit_.getText().trim().isNotEmpty() ? nameEdit_.getText().trim() : "Untitled Preset";
        editingPreset_.bpm = bpmSlider_.getValue();
        editingPreset_.audioKind = static_cast<PresetAudioKind>(std::clamp(audioKindBox_.getSelectedId() - 1, 0, 2));
        for (size_t i = 0; i < 4; ++i)
        {
            const auto lbl = padLabelEdits_[i].getText().trim();
            editingPreset_.padLabels[i] = lbl.isNotEmpty() ? lbl : ("PAD " + juce::String(static_cast<int>(i) + 1));
            editingPreset_.stemMuted[i] = ! stemOnBtns_[i].getToggleState();
        }
        editingPreset_.initialSliceLoopPad = sliceLoopBox_.getSelectedId() - 2;
        editingPreset_.loopWholeTrack = loopTrackBtn_.getToggleState();

        editingPreset_.pitchMode = (pitchModeBox_.getSelectedId() == 2) ? PitchMode::Octave : PitchMode::Percent;
        editingPreset_.pitchRangePercent = MiniScratchProcessor::pitchRangePercentForIndex(pctRangeBox_.getSelectedId() - 1);
        editingPreset_.pitchOctaveRange = std::clamp(octRangeBox_.getSelectedId(), 1, 6);
        editingPreset_.pitchSnapEnabled = pitchSnapBtn_.getToggleState();
        editingPreset_.pitchScale = static_cast<PitchScale>(
            std::clamp(scaleBox_.getSelectedId() - 1, 0, PitchQuantizer::kNumScales - 1));
        editingPreset_.pitchPolarityInverted = pitchInvBtn_.getToggleState();

        editingPreset_.slipmatTightness = slipSlider_.getValue();
        editingPreset_.brakeTimeSec = brakeSlider_.getValue();
        editingPreset_.channelLevel = static_cast<float>(lvlSlider_.getValue());
        editingPreset_.filterKnob = static_cast<float>(filtSlider_.getValue());
        editingPreset_.jogReverse = jogRevBtn_.getToggleState();
        editingPreset_.lowEqMode = lowEqBtn_.getToggleState();
        editingPreset_.routeToCrossfader = xfaderRouteBtn_.getToggleState();
        editingPreset_.defaultPadBank = static_cast<PadBank>(std::clamp(padBankBox_.getSelectedId() - 1, 0, 4));

        const int sel = proc_.getSelectedCrateIndex();
        const int savedIdx = proc_.addOrUpdatePreset(editingPreset_, sel);
        if (alsoLoadDeck == 0 || alsoLoadDeck == 1)
            (void) proc_.loadPresetToDeck(alsoLoadDeck, savedIdx);
        syncFromProcessor(true);
    }

    MiniScratchProcessor& proc_;
    CrateProject cachedCrate_ {};
    DeckPreset editingPreset_ {};
    std::shared_ptr<const LoadedSample> previewSample_;
    uint32_t lastRevision_ { 0 };
    int selectedCueIdx_ { 0 };
    std::unique_ptr<juce::FileChooser> fileChooser_;

    // Left pane widgets
    juce::Label crateHeader_;
    juce::Label crateFileHint_;
    juce::TextButton newCrateBtn_;
    juce::TextButton openCrateBtn_;
    juce::TextButton saveNowBtn_;
    juce::TextButton saveCrateBtn_;
    juce::TextButton addPresetBtn_;
    juce::TextButton capD1Btn_;
    juce::TextButton capD2Btn_;
    juce::TextButton moveUpBtn_;
    juce::TextButton moveDownBtn_;
    juce::TextButton delPresetBtn_;
    juce::ListBox crateList_;
    juce::TextButton previewBtn_;
    juce::TextButton loadD1Btn_;
    juce::TextButton loadD2Btn_;

    // Right pane widgets
    juce::Label editorTitle_;
    juce::Label nameLbl_, bpmLbl_, sourceLbl_, audioPathLabel_;
    juce::TextEditor nameEdit_;
    juce::Slider bpmSlider_;
    juce::ComboBox audioKindBox_;
    juce::TextButton pickAudioBtn_;

    PresetCueWaveformEditor cueWave_;
    std::array<juce::TextButton, 4> cueSelectBtns_;
    std::array<juce::Label, 4> cuePosLabels_;
    std::array<juce::TextEditor, 4> padLabelEdits_;

    juce::Label sliceLoopLbl_, bankLbl_, pitchLbl_;
    juce::ComboBox sliceLoopBox_, padBankBox_;
    juce::TextButton loopTrackBtn_;
    juce::ComboBox pitchModeBox_, pctRangeBox_, octRangeBox_, scaleBox_;
    juce::TextButton pitchSnapBtn_, pitchInvBtn_;

    juce::Label slipLbl_, brakeLbl_, lvlLbl_, filtLbl_;
    juce::Slider slipSlider_, brakeSlider_, lvlSlider_, filtSlider_;
    juce::TextButton jogRevBtn_, lowEqBtn_, xfaderRouteBtn_;
    std::array<juce::TextButton, 4> stemOnBtns_;

    juce::TextButton applySaveBtn_, applyLoad1Btn_, applyLoad2Btn_;
};

} // namespace miniscratch
