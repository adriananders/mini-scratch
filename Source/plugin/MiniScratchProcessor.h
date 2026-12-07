// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../core/controller/CanonicalMidiCodec.h"
#include "../core/controller/DirectMidiTransport.h"
#include "../core/controller/HidTransport.h"
#include "../core/controller/MixtrackGoMap.h"
#include "../core/dsp/ScratchEngine.h"
#include "../core/io/ConfigStore.h"
#include "../core/io/CrateStore.h"
#include "../core/io/SampleCache.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

namespace miniscratch
{

// Populated ONLY in Standalone builds by StandaloneAudioHook.cpp (nullptr in VST3/AU/Tests).
struct StandaloneAudioHost
{
    using DeviceManagerGetter = juce::AudioDeviceManager* (*)() noexcept;
    using SaveStateFn = void (*)() noexcept;
    using ConfigureSteamDeckFn = void (*)() noexcept;

    static DeviceManagerGetter getDeviceManager;
    static SaveStateFn saveDeviceState;
    static ConfigureSteamDeckFn configureSteamDeckWindow;

    [[nodiscard]] static bool isSteamDeckEnvironment() noexcept;
};

// MiniScratch JUCE AudioProcessor (Standalone, VST3, AU, AUv3).
// - All user/automatable parameters managed via AudioProcessorValueTreeState (APVTS)
// - Supports MPE (`supportsMPE() == true`) for native Ableton multi-channel MIDI preservation
// - Hot-switchable MIDI Mode (DAW-recordable Canonical Scratch-MIDI) vs. HID/Direct Mode
// - Zero heap allocations, zero locks inside processBlock()
class MiniScratchProcessor : public juce::AudioProcessor,
                             private juce::Timer
{
public:
    MiniScratchProcessor();
    ~MiniScratchProcessor() override;

    // AudioProcessor lifecycle
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    // Editor
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    // Metadata
    const juce::String getName() const override { return "MiniScratch"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    bool supportsMPE() const override { return true; }
    double getTailLengthSeconds() const override { return 1.5; }

    // Programs
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Portablism Battle Default"; }
    void changeProgramName(int, const juce::String&) override {}

    // Persistence
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Public control API (UI thread)
    static constexpr std::array<double, 7> kPitchRangePresets { 6.0, 8.0, 10.0, 16.0, 25.0, 50.0, 100.0 };
    static constexpr int kDefaultPitchRangeIndex = 6; // ±100%
    static constexpr int kDefaultPitchOctaveIndex = 1; // ±2 Octaves (indices 0..5 -> 1..6 octaves)
    [[nodiscard]] static double pitchRangePercentForIndex(int idx) noexcept;
    [[nodiscard]] static int pitchRangeIndexForPercent(double pct) noexcept;
    [[nodiscard]] static int pitchOctavesForIndex(int idx) noexcept;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState& apvts() noexcept { return apvts_; }

    void setInputMode(InputMode mode);
    [[nodiscard]] InputMode getInputMode() const noexcept
    {
        return static_cast<InputMode>(inputMode_.load(std::memory_order_acquire));
    }

    void setCanonicalMidiOutEnabled(bool enabled) noexcept
    {
        canonicalMidiOut_.store(enabled, std::memory_order_relaxed);
    }

    // Push a UI-originated touch/mouse control event onto the lock-free queue
    void pushUiControlEvent(const ControlEvent& evt) noexcept;

    // Load WAV/MP3/FLAC/Stems folder onto Deck 0 or Deck 1 (called from UI thread)
    bool loadAudioFileToDeck(int deckIndex, const juce::File& fileOrDir);
    void toggleSessionRecording();
    void calibrateCrossfaderLeft();
    void calibrateCrossfaderRight();
    void reconnectHardware();

    // Virtual Crate & Per-Deck Preset Management (UI / message thread — shared format with headless Pi!)
    [[nodiscard]] CrateProject getCrateSnapshot() const;
    [[nodiscard]] juce::File getCrateFile() const;
    [[nodiscard]] int getSelectedCrateIndex() const;
    [[nodiscard]] uint32_t getCrateRevision() const noexcept { return crateRevision_.load(std::memory_order_acquire); }
    [[nodiscard]] std::array<juce::String, 4> getDeckPadLabels(int deckIndex) const;

    void setCrateProject(CrateProject project,
                         const juce::File& file = {},
                         bool saveNow = true,
                         bool applySharedConfig = true);
    bool openCrateFile(const juce::File& file);
    bool saveCrateFile(const juce::File& file = {});
    void scrollCrateSelection(int delta);
    void selectCrateIndex(int index);
    void togglePreviewSelectedPreset();
    void stopCratePreview();
    bool loadPresetToDeck(int deckIndex, int presetIndex);
    bool loadSelectedPresetToDeck(int deckIndex);
    int addOrUpdatePreset(const DeckPreset& preset, int replaceIndex = -1);
    int captureDeckAsPreset(int deckIndex, const juce::String& name);
    bool deletePresetAt(int index);
    bool movePreset(int fromIndex, int toIndex);
    [[nodiscard]] std::shared_ptr<const LoadedSample> resolvePresetSampleForUi(const DeckPreset& preset);

    // Standalone Multi-Channel Main & Cue/PFL Output Routing (pair 0 = Ch 1-2, 1 = Ch 3-4, -1 = Disabled)
    void setStandaloneOutputRouting(int mainPairIndex, int cuePairIndex, bool persist = true);
    [[nodiscard]] int getStandaloneMainOutPair() const noexcept { return standaloneMainOutPair_.load(std::memory_order_relaxed); }
    [[nodiscard]] int getStandaloneCueOutPair() const noexcept { return standaloneCueOutPair_.load(std::memory_order_relaxed); }
    void loadStandaloneAudioRouting();
    void saveStandaloneAudioRouting() const;

    // Public helper for headless tests to pump pending crate/browse/load requests cleanly
    void processDeferredHardwareRequests();

    [[nodiscard]] juce::String getHardwareStatusText() const;

    // Mirror live hardware state into APVTS (called at 30 Hz on message thread)
    void syncEngineToParameters();

    ScratchEngine& engine() noexcept { return engine_; }
    const ScratchEngine& engine() const noexcept { return engine_; }
    MixtrackGoMap& hardwareMap() noexcept { return hwMap_; }

private:
    struct BlockOutputPointers
    {
        float* mainL { nullptr };
        float* mainR { nullptr };
        float* pflL { nullptr };
        float* pflR { nullptr };
        float* iso1L { nullptr };
        float* iso1R { nullptr };
        float* iso2L { nullptr };
        float* iso2R { nullptr };
    };

    void timerCallback() override;
    void syncParametersToEngine() noexcept;
    int decodeAndRelayMidi(juce::MidiBuffer& midiMessages) noexcept;
    BlockOutputPointers resolveOutputPointers(juce::AudioBuffer<float>& buffer) noexcept;
    [[nodiscard]] SharedConsoleConfig captureLiveSharedConfig() noexcept;
    void rememberLastCrateFile(const juce::File& file) const;

    struct DeckParamBindings
    {
        std::atomic<float>* pLevel { nullptr };
        std::atomic<float>* pFilter { nullptr };
        std::atomic<float>* pPitch { nullptr };
        std::atomic<float>* pPitchMode { nullptr };
        std::atomic<float>* pPitchRange { nullptr };
        std::atomic<float>* pPitchOctaveRange { nullptr };
        std::atomic<float>* pPitchSnap { nullptr };
        std::atomic<float>* pPitchScale { nullptr };
        std::atomic<float>* pPitchInvert { nullptr };
        std::atomic<float>* pSlipmat { nullptr };
        std::atomic<float>* pBrakeTime { nullptr };
        std::atomic<float>* pJogReverse { nullptr };
        std::atomic<float>* pLowEq { nullptr };
        std::atomic<float>* pLoopTrack { nullptr };
        std::atomic<float>* pXfader { nullptr };

        std::atomic<float> lastLevel { 0.9f };
        std::atomic<float> lastFilter { 0.0f };
        std::atomic<float> lastPitch { 0.0f };
        std::atomic<int> lastPitchModeIdx { 0 };
        std::atomic<int> lastPitchRangeIdx { kDefaultPitchRangeIndex };
        std::atomic<int> lastPitchOctaveIdx { kDefaultPitchOctaveIndex };
        std::atomic<bool> lastPitchSnap { false };
        std::atomic<int> lastPitchScaleIdx { 0 };
        std::atomic<bool> lastPitchInvert { false };
        std::atomic<float> lastSlipmat { 0.85f };
        std::atomic<float> lastBrakeTime { 0.28f };
        std::atomic<bool> lastJogReverse { false };
        std::atomic<bool> lastLowEq { false };
        std::atomic<bool> lastLoopTrack { true };
        std::atomic<bool> lastXfader { true };
    };

    juce::AudioProcessorValueTreeState apvts_;

    // Shared / Main Mixer atomic parameter pointers (read lock-free inside processBlock!)
    std::atomic<float>* pCrossfader_ { nullptr };
    std::atomic<float>* pCutInLag_ { nullptr };
    std::atomic<float>* pMainLevel_ { nullptr };
    std::atomic<float>* pCueLevel_ { nullptr };
    std::atomic<float>* pHamster_ { nullptr };
    std::atomic<float>* pMixMode_ { nullptr };
    std::atomic<float>* pFaderStart_ { nullptr };
    std::atomic<float>* pFlipMode_ { nullptr };
    std::atomic<float>* pFadeFxArmed_ { nullptr };

    // Independent per-deck APVTS parameter bindings (Deck 1 = [0], Deck 2 = [1])
    std::array<DeckParamBindings, 2> deckParams_ {};

    ScratchEngine engine_;
    SampleCache sampleCache_;
    MixtrackGoMap hwMap_;
    CanonicalMidiCodec midiCodec_;
    DirectMidiTransport directMidi_;
    HidTransport hidTransport_;

    std::atomic<uint8_t> inputMode_ { static_cast<uint8_t>(InputMode::MidiDawRecord) };
    std::atomic<bool> canonicalMidiOut_ { true };

    // Fixed pre-allocated audio-thread event staging buffer (zero heap alloc in processBlock!)
    static constexpr size_t kMaxBlockEvents = 256;
    std::array<ControlEvent, kMaxBlockEvents> blockEvents_ {};

    // Previous Shared APVTS parameter values (atomic so RT syncParametersToEngine and message-thread
    // syncEngineToParameters stay race-free and NEVER overwrite live hardware / crate changes!)
    std::atomic<float> lastParamXfader_ { 0.5f };
    std::atomic<float> lastParamCutInLag_ { 0.015f };
    std::atomic<float> lastParamMainLevel_ { 0.9f };
    std::atomic<float> lastParamCueLevel_ { 0.85f };
    std::atomic<bool> lastParamHamster_ { false };
    std::atomic<bool> lastParamMixMode_ { false };
    std::atomic<bool> lastParamFaderStart_ { false };
    std::atomic<bool> lastParamFlipMode_ { false };
    std::atomic<bool> lastParamFadeFxArmed_ { false };
    std::atomic<bool> mirroringToHost_ { false };

    std::array<juce::File, 2> loadedFiles_ {};
    std::array<int, 2> activeDeckPresets_ { 0, 1 };
    std::array<std::array<juce::String, 4>, 2> deckPadLabels_ {{
        { "C1 AHH", "C2 FRESH", "C3 BEEP", "C4 YEAH" },
        { "BAR 1",  "BAR 2",    "BAR 3",   "BAR 4" }
    }};
    mutable std::mutex crateMutex_;
    CrateProject crate_ {};
    juce::File crateFile_ {};
    std::atomic<uint32_t> crateRevision_ { 1 };
    int previewingPresetIndex_ { -1 };

    // Standalone stereo output pair routing (0 = Ch 1-2, 1 = Ch 3-4, -1 = Disabled/Use Main)
    std::atomic<int> standaloneMainOutPair_ { 0 };
    std::atomic<int> standaloneCueOutPair_ { 1 };

    double currentSampleRate_ { 48000.0 };
    int hotplugTickCounter_ { 0 };
    CanonicalMidiCodec standaloneMidiLoopbackCodec_;
    MixtrackGoMap standaloneLoopbackFallbackMap_;
};

} // namespace miniscratch
