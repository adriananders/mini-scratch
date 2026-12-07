// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../core/controller/CanonicalMidiCodec.h"
#include "../core/controller/MixtrackGoMap.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <memory>
#include <mutex>

namespace miniscratch
{

// Companion Ableton Live MIDI Bridge (Standalone Virtual CoreMIDI/ALSA Port + AU/VST3 MIDI-FX).
// In Standalone mode, opens the Numark MixTrack Go directly over USB/BLE CoreMIDI (bypassing
// Ableton Live's multi-channel flattening and CC-6 relative-jog deduplication!), converts all
// controls to collision-free Channel-1 Canonical Scratch-MIDI (14-bit Pitch Bend + CC 2/34 +
// CC 1/33 + Notes), and publishes the virtual port "MiniScratch Canonical MIDI" for Ableton Live.
class MiniScratchMidiBridgeProcessor : public juce::AudioProcessor,
                                       private juce::MidiInputCallback,
                                       private juce::Timer
{
public:
    static constexpr const char* kVirtualPortName = "MiniScratch Canonical MIDI";

    struct BridgeStatus
    {
        bool standaloneMode { false };
        bool hardwareConnected { false };
        bool virtualPortActive { false };
        juce::String hardwareName;
        juce::String virtualPortName;
        juce::String lastEventSummary;
        uint64_t translatedCount { 0 };
    };

    MiniScratchMidiBridgeProcessor();
    ~MiniScratchMidiBridgeProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MiniScratch MIDI Bridge"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Mixtrack Go -> Canonical Ch 1"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}

    [[nodiscard]] uint64_t getTranslatedCount() const noexcept
    {
        return translatedCount_.load(std::memory_order_relaxed);
    }

    [[nodiscard]] BridgeStatus getBridgeStatus() const;
    void reconnectStandaloneBridge();

private:
    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message) override;
    void timerCallback() override;

    void startStandaloneBridge();
    void closeStandaloneBridge();
    void pollHardwareHotPlug();
    [[nodiscard]] juce::MidiDeviceInfo findHardwareInput() const;
    [[nodiscard]] static juce::String describeEvent(const ControlEvent& evt);

    // Plugin processBlock() state (audio thread ONLY — zero locks, zero allocations!)
    MixtrackGoMap hwMap_;
    CanonicalMidiCodec codec_;
    juce::MidiBuffer outScratch_;

    // Standalone Virtual CoreMIDI Bridge state (MIDI callback + message-thread hotplug ONLY!)
    mutable std::mutex bridgeMutex_;
    MixtrackGoMap standaloneHwMap_;
    CanonicalMidiCodec standaloneCodec_;
    juce::MidiBuffer standaloneScratch_;
    std::unique_ptr<juce::MidiInput> hwMidiIn_;
    std::unique_ptr<juce::MidiOutput> virtualMidiOut_;
    juce::String connectedHwId_;
    juce::String connectedHwName_;
    juce::String lastEventSummary_ { "Waiting for controller input..." };

    std::atomic<uint64_t> translatedCount_ { 0 };
};

} // namespace miniscratch
