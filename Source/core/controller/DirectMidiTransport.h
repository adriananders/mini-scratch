// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ControlEventQueue.h"
#include "MixtrackGoMap.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <atomic>
#include <chrono>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace miniscratch
{

// Direct OS USB-MIDI & BLE-MIDI transport bypassing DAW routing (for Standalone, Raspi,
// non-recordable VST3/AU jamming, AND bidirectional LED feedback mirror in MIDI Mode!).
class DirectMidiTransport : private juce::MidiInputCallback
{
public:
    DirectMidiTransport(MixtrackGoMap& hwMap, ControlEventQueue<2048>& eventQueue);
    ~DirectMidiTransport() override;

    DirectMidiTransport(const DirectMidiTransport&) = delete;
    DirectMidiTransport& operator=(const DirectMidiTransport&) = delete;

    // Auto-detect and open the Mixtrack Go (or match a preferred substring).
    // If `openInput` is false, opens ONLY the LED feedback output mirror (ideal in MIDI DAW Mode!).
    bool openAuto(const juce::String& preferredName, bool openInput, bool openLedOutput = true);

    // Hot-plug monitor (call ~2 Hz from non-RT timer): detects unplug/replug and immediately
    // sends Exit-Demo SysEx (F0 7E 00 06 01 F7) + status dump when MixTrack Go appears!
    bool pollHotPlug(const juce::String& preferredName, bool wantInput, bool wantLedOutput = true);

    void close(bool sendShutdownSysex = false);

    [[nodiscard]] bool isInputOpen() const noexcept { return inputOpen_.load(std::memory_order_acquire); }
    [[nodiscard]] bool isOutputOpen() const noexcept { return outputOpen_.load(std::memory_order_acquire); }
    [[nodiscard]] juce::String getConnectedDeviceName() const;

    // Optional route-through callback (used in Standalone MIDI Mode to test Canonical Ch-1 codec!)
    void setRawMidiForwardCallback(std::function<void(const juce::MidiMessage&)> cb);

    // Called from 30 Hz UI/daemon timer (NOT audio thread!) to sync hardware LEDs
    void syncHardwareLeds(const ScratchEngine::LedState& state);
    void requestFullLedResync() noexcept;

private:
    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message) override;
    [[nodiscard]] juce::MidiDeviceInfo findMatchingDevice(const juce::Array<juce::MidiDeviceInfo>& list,
                                                          const juce::String& preferredName) const;

    MixtrackGoMap& map_;
    ControlEventQueue<2048>& queue_;

    mutable std::mutex mutex_;
    std::unique_ptr<juce::MidiInput> midiIn_;
    std::unique_ptr<juce::MidiOutput> midiOut_;
    juce::String connectedName_;
    juce::String connectedInId_;
    juce::String connectedOutId_;
    std::function<void(const juce::MidiMessage&)> rawForwardCb_;
    std::atomic<bool> inputOpen_ { false };
    std::atomic<bool> outputOpen_ { false };
    std::chrono::steady_clock::time_point lastOpenTime_ {};
    size_t postInitResyncStage_ { 0 };
    std::vector<juce::MidiMessage> ledScratchBuf_;
    std::deque<juce::MidiMessage> pendingLedOut_;
};

} // namespace miniscratch
