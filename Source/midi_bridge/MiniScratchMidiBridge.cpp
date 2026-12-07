// SPDX-License-Identifier: GPL-3.0-or-later
#include "MiniScratchMidiBridge.h"
#include "../core/io/ConfigStore.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace miniscratch
{

namespace
{
class BridgeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BridgeEditor(MiniScratchMidiBridgeProcessor& proc)
        : AudioProcessorEditor(proc), proc_(proc)
    {
        reconnectBtn_.setButtonText("RECONNECT");
        reconnectBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1b2333));
        reconnectBtn_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff00e5ff));
        reconnectBtn_.onClick = [this] {
            proc_.reconnectStandaloneBridge();
            repaint();
        };
        addAndMakeVisible(reconnectBtn_);

        setSize(520, 224);
        startTimerHz(15);
    }

    ~BridgeEditor() override { stopTimer(); }

    void resized() override
    {
        reconnectBtn_.setBounds(getWidth() - 118, 16, 98, 26);
    }

    void paint(juce::Graphics& g) override
    {
        const auto st = proc_.getBridgeStatus();
        reconnectBtn_.setVisible(st.standaloneMode);

        g.fillAll(juce::Colour(0xff0b0e14));
        const auto frame = getLocalBounds().toFloat().reduced(8.0f);
        g.setColour(juce::Colour(0xff131926));
        g.fillRoundedRectangle(frame, 10.0f);
        g.setColour(juce::Colour(0xff253147));
        g.drawRoundedRectangle(frame, 10.0f, 1.2f);

        // Header
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
        g.drawText("MINISCRATCH MIDI BRIDGE", 20, 16, 290, 22, juce::Justification::left);

        g.setColour(juce::Colour(0xff7f8fa6));
        g.setFont(juce::FontOptions(11.0f));
        g.drawText(juce::String::fromUTF8("GlitchyGloomy \xc2\xb7 Direct USB -> Ableton Channel-1 Canonical Scratch-MIDI"),
                   20, 37, getWidth() - 150, 16, juce::Justification::left);

        // Status rows card
        const juce::Rectangle<float> card(20.0f, 62.0f, static_cast<float>(getWidth() - 40), 92.0f);
        g.setColour(juce::Colour(0xff0d121c));
        g.fillRoundedRectangle(card, 7.0f);
        g.setColour(juce::Colour(0xff1e293b));
        g.drawRoundedRectangle(card, 7.0f, 1.0f);

        auto drawStatusRow = [&](int y, juce::Colour dotCol, const juce::String& label, const juce::String& value) {
            g.setColour(dotCol.withAlpha(0.28f));
            g.fillEllipse(30.0f, static_cast<float>(y + 4), 12.0f, 12.0f);
            g.setColour(dotCol);
            g.fillEllipse(33.0f, static_cast<float>(y + 7), 6.0f, 6.0f);

            g.setColour(juce::Colour(0xff8e9bb0));
            g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
            g.drawText(label, 48, y, 118, 20, juce::Justification::left);

            g.setColour(juce::Colours::white);
            g.setFont(juce::FontOptions(12.0f));
            g.drawText(value, 168, y, getWidth() - 196, 20, juce::Justification::left, true);
        };

        const auto hwCol = st.hardwareConnected ? juce::Colour(0xff10e88a) : juce::Colour(0xffffb020);
        const auto hwText = st.standaloneMode
                                ? (st.hardwareConnected ? st.hardwareName : "Waiting for Numark MixTrack Go...")
                                : "Host MIDI Track Input (AU / VST3)";
        drawStatusRow(70, hwCol, "HARDWARE IN:", hwText);

        const auto outCol = st.virtualPortActive ? juce::Colour(0xff00e5ff) : juce::Colour(0xffff6e1a);
        const auto outText = st.standaloneMode
                                 ? (st.virtualPortActive
                                        ? (st.virtualPortName + "  (Virtual Port Active)")
                                        : "Virtual MIDI port unavailable on this OS")
                                 : "Host MIDI Output (Channel 1 Canonical)";
        drawStatusRow(97, outCol, "CANONICAL OUT:", outText);

        drawStatusRow(124, juce::Colour(0xff10e88a), "LIVE ACTIVITY:",
                      juce::String(st.translatedCount) + juce::String::fromUTF8(" msgs  \xc2\xb7  ") + st.lastEventSummary);

        // Ableton Live instructions footer
        g.setColour(juce::Colour(0xff9eb0c9));
        g.setFont(juce::FontOptions(11.0f));
        g.drawFittedText("Ableton Live Setup: Settings -> Link, Tempo & MIDI -> enable Track for "
                         "\"MiniScratch Canonical MIDI\" (disable raw MixTrack Go Track input), then set your "
                         "MiniScratch track MIDI From -> \"MiniScratch Canonical MIDI\".",
                         20, 164, getWidth() - 40, 44, juce::Justification::topLeft, 3);
    }

private:
    void timerCallback() override { repaint(); }
    MiniScratchMidiBridgeProcessor& proc_;
    juce::TextButton reconnectBtn_;
};
} // namespace

MiniScratchMidiBridgeProcessor::MiniScratchMidiBridgeProcessor()
    : AudioProcessor(BusesProperties())
{
    const auto userMapFile = ConfigStore::getDefaultUserDataDir().getChildFile("mixtrack_go_map.json");
    if (userMapFile.existsAsFile())
    {
        hwMap_.loadProfileJson(userMapFile);
        standaloneHwMap_.loadProfileJson(userMapFile);
    }
    codec_.setIntervalsPerRev(hwMap_.getProfile().intervalsPerRev);
    standaloneCodec_.setIntervalsPerRev(standaloneHwMap_.getProfile().intervalsPerRev);
    standaloneScratch_.ensureSize(256);

    if (wrapperType == wrapperType_Standalone)
    {
        startStandaloneBridge();
        startTimer(500); // 2 Hz USB/BLE hot-plug monitor
    }
}

MiniScratchMidiBridgeProcessor::~MiniScratchMidiBridgeProcessor()
{
    stopTimer();
    closeStandaloneBridge();
}

void MiniScratchMidiBridgeProcessor::prepareToPlay(double /*sampleRate*/, int /*samplesPerBlock*/)
{
    codec_.reset();
    outScratch_.ensureSize(4096);
}

void MiniScratchMidiBridgeProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                                  juce::MidiBuffer& midiMessages)
{
    buffer.clear();
    outScratch_.clear();

    uint64_t count = 0;
    for (const auto metadata : midiMessages)
    {
        ControlEvent evt {};
        if (hwMap_.translateHardwareMidi(metadata.getMessage(), metadata.samplePosition, evt))
        {
            codec_.encodeEvent(evt, outScratch_, metadata.samplePosition);
            ++count;
        }
        else
        {
            // Pass through standard notes/CCs untouched (e.g., external MIDI keyboards playing Pitch Synth)
            outScratch_.addEvent(metadata.getMessage(), metadata.samplePosition);
        }
    }

    if (count > 0)
        translatedCount_.fetch_add(count, std::memory_order_relaxed);

    midiMessages.swapWith(outScratch_);
}

juce::MidiDeviceInfo MiniScratchMidiBridgeProcessor::findHardwareInput() const
{
    const auto devices = juce::MidiInput::getAvailableDevices();
    const auto& prof = standaloneHwMap_.getProfile();
    for (const auto& d : devices)
    {
        if (d.name.equalsIgnoreCase(kVirtualPortName))
            continue;
        if (d.name.containsIgnoreCase(prof.deviceNameMatch)
            || d.name.containsIgnoreCase(prof.altNameMatch)
            || d.name.containsIgnoreCase("MixTrack")
            || d.name.containsIgnoreCase("Numark"))
        {
            return d;
        }
    }
    return {};
}

void MiniScratchMidiBridgeProcessor::startStandaloneBridge()
{
    closeStandaloneBridge();

    std::unique_ptr<juce::MidiOutput> newOut;
#if JUCE_MAC || JUCE_LINUX
    newOut = juce::MidiOutput::createNewDevice(kVirtualPortName);
#endif

    {
        std::scoped_lock lock(bridgeMutex_);
        standaloneCodec_.reset();
        virtualMidiOut_ = std::move(newOut);
    }

    const auto hwInfo = findHardwareInput();
    if (hwInfo.identifier.isNotEmpty())
    {
        if (auto newIn = juce::MidiInput::openDevice(hwInfo.identifier, this))
        {
            newIn->start();
            std::scoped_lock lock(bridgeMutex_);
            hwMidiIn_ = std::move(newIn);
            connectedHwId_ = hwInfo.identifier;
            connectedHwName_ = hwInfo.name;
        }
    }
}

void MiniScratchMidiBridgeProcessor::closeStandaloneBridge()
{
    std::unique_ptr<juce::MidiInput> oldIn;
    std::unique_ptr<juce::MidiOutput> oldOut;
    {
        std::scoped_lock lock(bridgeMutex_);
        oldIn = std::move(hwMidiIn_);
        oldOut = std::move(virtualMidiOut_);
        connectedHwId_.clear();
        connectedHwName_.clear();
    }
    if (oldIn != nullptr)
        oldIn->stop();
    oldIn.reset();
    oldOut.reset();
}

void MiniScratchMidiBridgeProcessor::reconnectStandaloneBridge()
{
    if (wrapperType == wrapperType_Standalone)
        startStandaloneBridge();
}

void MiniScratchMidiBridgeProcessor::pollHardwareHotPlug()
{
    const auto hwInfo = findHardwareInput();

    bool needsReconnect = false;
    bool needsDisconnect = false;
    {
        std::scoped_lock lock(bridgeMutex_);
        const bool wasOpen = (hwMidiIn_ != nullptr);
        if (wasOpen && (hwInfo.identifier.isEmpty() || hwInfo.identifier != connectedHwId_))
            needsDisconnect = true;
        if ((! wasOpen || needsDisconnect) && hwInfo.identifier.isNotEmpty())
            needsReconnect = true;
    }

    if (needsDisconnect)
    {
        std::unique_ptr<juce::MidiInput> oldIn;
        {
            std::scoped_lock lock(bridgeMutex_);
            oldIn = std::move(hwMidiIn_);
            connectedHwId_.clear();
            connectedHwName_.clear();
        }
        if (oldIn != nullptr)
            oldIn->stop();
    }

    if (needsReconnect)
    {
        if (auto newIn = juce::MidiInput::openDevice(hwInfo.identifier, this))
        {
            newIn->start();
            std::scoped_lock lock(bridgeMutex_);
            hwMidiIn_ = std::move(newIn);
            connectedHwId_ = hwInfo.identifier;
            connectedHwName_ = hwInfo.name;
            standaloneCodec_.reset();
        }
    }
}

void MiniScratchMidiBridgeProcessor::timerCallback()
{
    pollHardwareHotPlug();
}

juce::String MiniScratchMidiBridgeProcessor::describeEvent(const ControlEvent& evt)
{
    const juce::String deckStr = (evt.deck == 0) ? "D1 " : (evt.deck == 1 ? "D2 " : "");
    switch (static_cast<int>(evt.id))
    {
        case static_cast<int>(ControlId::JogDeltaTicks):  return deckStr + "Platter Scratch (" + juce::String(evt.intValue) + ")";
        case static_cast<int>(ControlId::JogNudgeRim):    return deckStr + "Platter Rim (" + juce::String(evt.intValue) + ")";
        case static_cast<int>(ControlId::JogTouch):       return deckStr + (evt.intValue != 0 ? "Platter Touch" : "Platter Release");
        case static_cast<int>(ControlId::CrossfaderPos):  return "Crossfader (" + juce::String(evt.floatValue, 2) + ")";
        case static_cast<int>(ControlId::PitchFader):     return deckStr + "Pitch (" + juce::String(evt.floatValue, 2) + ")";
        case static_cast<int>(ControlId::FilterOrLowEq):  return deckStr + "Filter (" + juce::String(evt.floatValue, 2) + ")";
        case static_cast<int>(ControlId::ChannelLevel):   return deckStr + "Level (" + juce::String(evt.floatValue, 2) + ")";
        case static_cast<int>(ControlId::MainLevel):      return "Main Level (" + juce::String(evt.floatValue, 2) + ")";
        case static_cast<int>(ControlId::CueLevel):       return "Cue Level (" + juce::String(evt.floatValue, 2) + ")";
        case static_cast<int>(ControlId::CutInLag):       return "Cut-In (" + juce::String(evt.floatValue, 3) + ")";
        case static_cast<int>(ControlId::HamsterToggle):  return "Hamster Toggle";
        case static_cast<int>(ControlId::DualCutToggle):  return "Mix Mode Toggle";
        case static_cast<int>(ControlId::PlayPause):      return deckStr + "Play/Pause";
        case static_cast<int>(ControlId::CueButton):      return deckStr + "Cue";
        case static_cast<int>(ControlId::HotCueTrigger):  return deckStr + "Hot Cue " + juce::String(evt.intValue + 1);
        default:                                          return deckStr + "Control #" + juce::String(static_cast<int>(evt.id));
    }
}

void MiniScratchMidiBridgeProcessor::handleIncomingMidiMessage(juce::MidiInput* /*source*/,
                                                               const juce::MidiMessage& message)
{
    std::scoped_lock lock(bridgeMutex_);
    if (virtualMidiOut_ == nullptr)
        return;

    ControlEvent evt {};
    if (! standaloneHwMap_.translateHardwareMidi(message, 0, evt))
        return;

    standaloneScratch_.clear();
    standaloneCodec_.encodeEvent(evt, standaloneScratch_, 0);
    if (standaloneScratch_.isEmpty())
        return;

    uint64_t sent = 0;
    for (const auto meta : standaloneScratch_)
    {
        virtualMidiOut_->sendMessageNow(meta.getMessage());
        ++sent;
    }
    if (sent > 0)
    {
        translatedCount_.fetch_add(sent, std::memory_order_relaxed);
        lastEventSummary_ = describeEvent(evt);
    }
}

MiniScratchMidiBridgeProcessor::BridgeStatus MiniScratchMidiBridgeProcessor::getBridgeStatus() const
{
    BridgeStatus st {};
    st.standaloneMode = (wrapperType == wrapperType_Standalone);
    st.translatedCount = translatedCount_.load(std::memory_order_relaxed);
    std::scoped_lock lock(bridgeMutex_);
    st.hardwareConnected = (hwMidiIn_ != nullptr);
    st.virtualPortActive = (virtualMidiOut_ != nullptr);
    st.hardwareName = connectedHwName_;
    st.virtualPortName = kVirtualPortName;
    st.lastEventSummary = lastEventSummary_;
    return st;
}

juce::AudioProcessorEditor* MiniScratchMidiBridgeProcessor::createEditor()
{
    return new BridgeEditor(*this);
}

} // namespace miniscratch

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new miniscratch::MiniScratchMidiBridgeProcessor();
}
