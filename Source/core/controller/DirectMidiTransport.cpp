// SPDX-License-Identifier: GPL-3.0-or-later
#include "DirectMidiTransport.h"

#include <chrono>

namespace miniscratch
{

DirectMidiTransport::DirectMidiTransport(MixtrackGoMap& hwMap, ControlEventQueue<2048>& eventQueue)
    : map_(hwMap), queue_(eventQueue)
{
    ledScratchBuf_.reserve(32);
}

DirectMidiTransport::~DirectMidiTransport()
{
    close(true);
}

juce::MidiDeviceInfo DirectMidiTransport::findMatchingDevice(const juce::Array<juce::MidiDeviceInfo>& list,
                                                             const juce::String& preferredName) const
{
    for (const auto& d : list)
    {
        if (preferredName.isNotEmpty() && d.name.containsIgnoreCase(preferredName))
            return d;
    }
    for (const auto& d : list)
    {
        if (d.name.containsIgnoreCase(map_.getProfile().deviceNameMatch)
            || d.name.containsIgnoreCase(map_.getProfile().altNameMatch)
            || d.name.containsIgnoreCase("MixTrack")
            || d.name.containsIgnoreCase("Numark"))
            return d;
    }
    return {};
}

bool DirectMidiTransport::openAuto(const juce::String& preferredName, bool openInput, bool openLedOutput)
{
    close(false);

    const auto inList = openInput ? juce::MidiInput::getAvailableDevices() : juce::Array<juce::MidiDeviceInfo> {};
    const auto outList = openLedOutput ? juce::MidiOutput::getAvailableDevices() : juce::Array<juce::MidiDeviceInfo> {};

    const auto inInfo = openInput ? findMatchingDevice(inList, preferredName) : juce::MidiDeviceInfo {};
    const auto outInfo = openLedOutput ? findMatchingDevice(outList, preferredName) : juce::MidiDeviceInfo {};

    std::scoped_lock lock(mutex_);
    bool anyOpened = false;

    if (openInput && inInfo.identifier.isNotEmpty())
    {
        midiIn_ = juce::MidiInput::openDevice(inInfo.identifier, this);
        if (midiIn_ != nullptr)
        {
            midiIn_->start();
            connectedName_ = inInfo.name;
            connectedInId_ = inInfo.identifier;
            inputOpen_.store(true, std::memory_order_release);
            anyOpened = true;
        }
    }

    if (openLedOutput && outInfo.identifier.isNotEmpty())
    {
        midiOut_ = juce::MidiOutput::openDevice(outInfo.identifier);
        if (midiOut_ != nullptr)
        {
            if (connectedName_.isEmpty())
                connectedName_ = outInfo.name;
            connectedOutId_ = outInfo.identifier;
            outputOpen_.store(true, std::memory_order_release);
            map_.resetLedCache();
            pendingLedOut_.clear();
            lastOpenTime_ = std::chrono::steady_clock::now();
            postInitResyncStage_ = 0;

            // Exit Demo Attract Lightshow (F0 7E 7F/00 06 01 F7) + Host Control + Knob/Fader Dump!
            for (const auto& sysex : MixtrackGoMap::buildInitHandshakeMessages())
                midiOut_->sendMessageNow(sysex);

            anyOpened = true;
        }
    }

    return anyOpened;
}

namespace
{
struct PortCheck
{
    bool missing { false };
    bool arrived { false };
    bool unwanted { false };
};

[[nodiscard]] PortCheck checkPortState(bool wanted,
                                       bool isOpen,
                                       const juce::String& currentId,
                                       const juce::String& connectedId)
{
    PortCheck r {};
    r.missing = wanted && isOpen && (currentId.isEmpty() || currentId != connectedId);
    r.arrived = wanted && ! isOpen && currentId.isNotEmpty();
    r.unwanted = ! wanted && isOpen;
    return r;
}
} // namespace

bool DirectMidiTransport::pollHotPlug(const juce::String& preferredName, bool wantInput, bool wantLedOutput)
{
    const auto inList = wantInput ? juce::MidiInput::getAvailableDevices() : juce::Array<juce::MidiDeviceInfo> {};
    const auto outList = wantLedOutput ? juce::MidiOutput::getAvailableDevices() : juce::Array<juce::MidiDeviceInfo> {};

    const auto inInfo = wantInput ? findMatchingDevice(inList, preferredName) : juce::MidiDeviceInfo {};
    const auto outInfo = wantLedOutput ? findMatchingDevice(outList, preferredName) : juce::MidiDeviceInfo {};

    bool needsReopen = false;
    bool needsClose = false;
    {
        std::scoped_lock lock(mutex_);
        const auto inState = checkPortState(wantInput, inputOpen_.load(std::memory_order_acquire),
                                            inInfo.identifier, connectedInId_);
        const auto outState = checkPortState(wantLedOutput, outputOpen_.load(std::memory_order_acquire),
                                             outInfo.identifier, connectedOutId_);

        needsClose = inState.missing || outState.missing || inState.unwanted;
        const bool anyAvailable = inInfo.identifier.isNotEmpty() || outInfo.identifier.isNotEmpty();
        needsReopen = inState.arrived || outState.arrived || (needsClose && anyAvailable);
    }

    if (needsReopen)
        return openAuto(preferredName, wantInput, wantLedOutput);

    if (needsClose)
        close(false);

    return false;
}

void DirectMidiTransport::close(bool sendShutdownSysex)
{
    std::scoped_lock lock(mutex_);
    inputOpen_.store(false, std::memory_order_release);
    outputOpen_.store(false, std::memory_order_release);
    pendingLedOut_.clear();
    if (midiIn_ != nullptr)
    {
        midiIn_->stop();
        midiIn_.reset();
    }
    if (midiOut_ != nullptr)
    {
        if (sendShutdownSysex)
        {
            for (const auto& m : MixtrackGoMap::buildShutdownMessages())
                midiOut_->sendMessageNow(m);
        }
        midiOut_.reset();
    }
    connectedName_.clear();
    connectedInId_.clear();
    connectedOutId_.clear();
}

juce::String DirectMidiTransport::getConnectedDeviceName() const
{
    std::scoped_lock lock(mutex_);
    return connectedName_;
}

void DirectMidiTransport::setRawMidiForwardCallback(std::function<void(const juce::MidiMessage&)> cb)
{
    std::scoped_lock lock(mutex_);
    rawForwardCb_ = std::move(cb);
}

void DirectMidiTransport::requestFullLedResync() noexcept
{
    std::scoped_lock lock(mutex_);
    map_.resetLedCache();
}

void DirectMidiTransport::syncHardwareLeds(const ScratchEngine::LedState& state)
{
    if (! outputOpen_.load(std::memory_order_acquire))
        return;

    std::scoped_lock lock(mutex_);
    if (midiOut_ == nullptr)
        return;

    // MixTrack Go finishes stopping its attract lightshow ~1.5-2.2s after Exit-Demo SysEx
    // and can wipe LEDs sent earlier. Re-assert full LED state across wall-clock milestones!
    static constexpr std::array<int64_t, 5> kResyncDelaysMs { 250, 900, 1600, 2300, 3200 };
    if (postInitResyncStage_ < kResyncDelaysMs.size())
    {
        const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::steady_clock::now() - lastOpenTime_)
                                   .count();
        if (elapsedMs >= kResyncDelaysMs[postInitResyncStage_])
        {
            while (postInitResyncStage_ < kResyncDelaysMs.size()
                   && elapsedMs >= kResyncDelaysMs[postInitResyncStage_])
                ++postInitResyncStage_;
            pendingLedOut_.clear();
            map_.resetLedCache();
        }
    }

    ledScratchBuf_.clear();
    map_.buildLedDiffMessages(state, ledScratchBuf_);
    for (const auto& m : ledScratchBuf_)
        pendingLedOut_.push_back(m);

    // Pace LED writes (max 10 msgs / 33 ms tick) so the MixTrack Go MCU USB-MIDI RX FIFO never drops bursts!
    constexpr size_t kMaxMsgsPerTick = 10;
    size_t sent = 0;
    while (! pendingLedOut_.empty() && sent < kMaxMsgsPerTick)
    {
        midiOut_->sendMessageNow(pendingLedOut_.front());
        pendingLedOut_.pop_front();
        ++sent;
    }
}

void DirectMidiTransport::handleIncomingMidiMessage(juce::MidiInput* /*source*/,
                                                    const juce::MidiMessage& message)
{
    std::function<void(const juce::MidiMessage&)> forward;
    {
        std::scoped_lock lock(mutex_);
        forward = rawForwardCb_;
    }
    if (forward)
    {
        forward(message);
        return;
    }

    ControlEvent evt {};
    if (map_.translateHardwareMidi(message, 0, evt))
    {
        const auto nowNs = std::chrono::steady_clock::now().time_since_epoch();
        evt.timestampNs = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(nowNs).count());
        (void) queue_.push(evt);
    }
}

} // namespace miniscratch
