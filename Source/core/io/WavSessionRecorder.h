// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

#include <atomic>
#include <memory>

namespace miniscratch
{

// Lock-free 24-bit WAV session recorder inspired by SC500 direct USB recording.
// Audio thread pushes samples through juce::AudioFormatWriter::ThreadedWriter's lock-free FIFO.
class WavSessionRecorder
{
public:
    WavSessionRecorder();
    ~WavSessionRecorder();

    WavSessionRecorder(const WavSessionRecorder&) = delete;
    WavSessionRecorder& operator=(const WavSessionRecorder&) = delete;

    // Called from UI / headless control thread (NOT audio thread!)
    bool startRecording(const juce::File& outputDirectory, double sampleRate, int numChannels = 2);
    void stopRecording();

    [[nodiscard]] bool isRecording() const noexcept { return recording_.load(std::memory_order_acquire); }
    [[nodiscard]] juce::File getLastRecordedFile() const;

    // Called safely from real-time audio thread (zero heap allocations, zero locks!)
    void pushAudioBlock(const float* const* channelData, int numChannels, int numSamples) noexcept;

private:
    juce::TimeSliceThread writerThread_ { "MiniScratchWavWriter" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> threadedWriter_;
    std::atomic<juce::AudioFormatWriter::ThreadedWriter*> activeWriter_ { nullptr };
    std::atomic<bool> recording_ { false };
    juce::File lastFile_;
};

} // namespace miniscratch
