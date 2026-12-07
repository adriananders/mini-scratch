// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../controller/ControlEvent.h"
#include "../controller/ControlEventQueue.h"
#include "../io/ConfigStore.h"
#include "../io/SampleCache.h"
#include "../io/WavSessionRecorder.h"
#include "BattleCrossfader.h"
#include "ScratchDeck.h"
#include "TrainingEngine.h"

#include <array>
#include <atomic>

namespace miniscratch
{

// Top-level headless-safe MiniScratch Dual-Deck Portablism Engine.
// Owns Deck 1, Deck 2, BattleCrossfader, TrainingEngine, and real-time audio routing:
// - Main Stereo Out (Ch 0-1)
// - Optional Headphone PFL Out (Ch 2-3, including private Metronome & Audio Confirmation Cues)
// - Optional Isolated Deck 1 / Deck 2 side-buses for DAW multi-out mixing
class ScratchEngine
{
public:
    struct LedState
    {
        std::array<bool, 2> playLit { false, false };
        std::array<bool, 2> cueLit { false, false };
        std::array<bool, 2> syncLit { false, false };
        std::array<bool, 2> pflLit { false, false };
        std::array<bool, 2> acapellaLit { false, false };
        std::array<bool, 2> instrumentalLit { false, false };
        std::array<PadBank, 2> padBank { PadBank::HotCues, PadBank::HotCues };
        std::array<int8_t, 2> activeLoopPad { -1, -1 };
        std::array<int8_t, 2> sliceLoopPad { -1, -1 };
        std::array<std::array<bool, 4>, 2> cueSet {{ { true, true, true, true }, { true, true, true, true } }};
        std::array<std::array<bool, 4>, 2> stemActive {{ { true, true, true, true }, { true, true, true, true } }};
        bool fadeFxArmed { false };
        bool recordingWav { false };
    };

    void prepare(double sampleRate, int maxBlockSize) noexcept;
    void reset() noexcept;

    // Load default synthesized skipless scratch + 4-stem looper starter assets
    void loadDefaultStarterSamples();

    void applyConfig(const AppConfig& cfg) noexcept;
    [[nodiscard]] AppConfig exportConfig() const noexcept;

    // Apply a single timestamped ControlEvent on the audio thread
    void applyControlEvent(const ControlEvent& evt) noexcept;

    // Lock-free queue for HardwareIoThread -> audio thread handoff
    ControlEventQueue<2048>& hardwareEventQueue() noexcept { return hwQueue_; }

    // Render one audio block cleanly, consuming sample-accurate sorted events if provided.
    // mainOutL/R: required stereo output
    // pflOutL/R: optional headphone PFL output (may be nullptr)
    // isoDeck1L/R, isoDeck2L/R: optional isolated DAW buses (may be nullptr)
    void renderBlock(float* mainOutL,
                     float* mainOutR,
                     int numSamples,
                     const ControlEvent* sortedEvents = nullptr,
                     int numSortedEvents = 0,
                     float* pflOutL = nullptr,
                     float* pflOutR = nullptr,
                     float* isoDeck1L = nullptr,
                     float* isoDeck1R = nullptr,
                     float* isoDeck2L = nullptr,
                     float* isoDeck2R = nullptr) noexcept;

    // Host DAW BPM sync (safe on audio thread)
    void setHostBpm(double bpm) noexcept;
    [[nodiscard]] double getHostBpm() const noexcept { return hostBpm_; }

    void setMainLevel(float level01) noexcept;
    void setCueLevel(float level01) noexcept;
    [[nodiscard]] float getMainLevel() const noexcept { return mainLevel_.load(std::memory_order_relaxed); }
    [[nodiscard]] float getCueLevel() const noexcept { return cueLevel_.load(std::memory_order_relaxed); }

    void setTopology(DeckTopology topo) noexcept { topology_ = topo; }
    [[nodiscard]] DeckTopology getTopology() const noexcept { return topology_; }

    void setFlipMode(bool flip) noexcept { flipMode_.store(flip, std::memory_order_relaxed); }
    [[nodiscard]] bool isFlipMode() const noexcept { return flipMode_.load(std::memory_order_relaxed); }

    // Trigger subtle confirmation beep (PFL headphone bus or Main out for audio routing tests)
    void triggerPflAudioCue(int beepCount, float freqHz = 880.0f) noexcept;
    void triggerMainAudioCue(int beepCount, float freqHz = 660.0f) noexcept;

    // Lock-free Virtual Crate Browse Preview player (routes to Cue/PFL when present, else Main!)
    void startPreview(const std::shared_ptr<const LoadedSample>& sample, double startNorm = 0.0);
    void stopPreview() noexcept;
    [[nodiscard]] bool isPreviewPlaying() const noexcept { return previewActive_.load(std::memory_order_acquire); }

    // Direct accessors
    ScratchDeck& deck(int index) noexcept { return decks_[index == 0 ? 0u : 1u]; }
    const ScratchDeck& deck(int index) const noexcept { return decks_[index == 0 ? 0u : 1u]; }
    BattleCrossfader& crossfader() noexcept { return crossfader_; }
    const BattleCrossfader& crossfader() const noexcept { return crossfader_; }
    TrainingEngine& training() noexcept { return training_; }
    const TrainingEngine& training() const noexcept { return training_; }
    WavSessionRecorder& recorder() noexcept { return recorder_; }
    const WavSessionRecorder& recorder() const noexcept { return recorder_; }

    // UI / Controller state query
    [[nodiscard]] LedState getLedState() const noexcept;
    [[nodiscard]] bool consumePendingRecordToggle() noexcept { return recordToggleRequested_.exchange(false); }
    [[nodiscard]] bool consumePendingRandomSample() noexcept { return randomSampleRequested_.exchange(false); }
    [[nodiscard]] int consumePendingBrowseDelta() noexcept { return browseDeltaPending_.exchange(0); }
    [[nodiscard]] bool consumePendingBrowsePush() noexcept { return browsePushRequested_.exchange(false); }
    [[nodiscard]] int consumePendingLoadDeck() noexcept { return loadDeckRequested_.exchange(-1); }

private:
    [[nodiscard]] int mapLogicalDeck(uint8_t rawDeck) const noexcept;
    [[nodiscard]] float processAudioCueBeep() noexcept;
    [[nodiscard]] float processMainCueBeep() noexcept;
    void processPreviewSample(float& outL, float& outR) noexcept;
    bool applyDeckMotionAndTransport(ScratchDeck& d, const ControlEvent& evt) noexcept;
    bool applyDeckPadsAndStems(ScratchDeck& d, const ControlEvent& evt, bool pressed, bool shifted) noexcept;
    bool applyMixerEvent(ScratchDeck& d, const ControlEvent& evt) noexcept;
    void applyModeAndLibraryEvent(ScratchDeck& d, int dIdx, const ControlEvent& evt) noexcept;
    void mixPflSample(float d1L, float d1R, float d2L, float d2R,
                      float mixL, float mixR, float auxMono,
                      float prevL, float prevR,
                      float& outL, float& outR) const noexcept;

    // Ordered by alignment (cache-line -> 8-byte -> 4-byte -> 1-byte) for minimal struct padding
    ControlEventQueue<2048> hwQueue_ {};

    double sampleRate_ { 48000.0 };
    double hostBpm_ { 92.0 };
    double cueBeepPhase_ { 0.0 };
    double mainBeepPhase_ { 0.0 };
    size_t previewRingWrite_ { 0 };
    std::atomic<const LoadedSample*> previewSample_ { nullptr };
    std::atomic<double> previewStartNorm_ { 0.0 };
    double previewPlayhead_ { 0.0 };

    static constexpr size_t kPreviewRingSize = 4;
    std::array<std::shared_ptr<const LoadedSample>, kPreviewRingSize> previewOwnerRing_ {};
    BattleCrossfader crossfader_ {};
    WavSessionRecorder recorder_ {};
    TrainingEngine training_ {};
    std::array<ScratchDeck, 2> decks_ {};

    std::atomic<float> mainLevel_ { 0.9f };
    std::atomic<float> cueLevel_ { 0.85f };
    float smoothMainLevel_ { 0.9f };
    float smoothCueLevel_ { 0.85f };
    std::atomic<int> cueBeepCount_ { 0 };
    std::atomic<float> cueBeepFreq_ { 880.0f };
    int cueBeepSamplesLeft_ { 0 };
    int cueBeepPauseSamples_ { 0 };
    std::atomic<int> mainBeepCount_ { 0 };
    std::atomic<float> mainBeepFreq_ { 660.0f };
    int mainBeepSamplesLeft_ { 0 };
    int mainBeepPauseSamples_ { 0 };
    std::atomic<uint32_t> previewTriggerGen_ { 0 };
    uint32_t lastPreviewGen_ { 0 };
    float previewGain_ { 0.0f };
    std::atomic<int> browseDeltaPending_ { 0 };
    std::atomic<int> loadDeckRequested_ { -1 };

    DeckTopology topology_ { DeckTopology::PortablismSplit };
    std::atomic<bool> flipMode_ { false };
    std::atomic<bool> previewActive_ { false };
    std::atomic<bool> recordToggleRequested_ { false };
    std::atomic<bool> randomSampleRequested_ { false };
    std::atomic<bool> browsePushRequested_ { false };
};

} // namespace miniscratch
