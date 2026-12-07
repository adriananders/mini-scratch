// SPDX-License-Identifier: GPL-3.0-or-later
#include "WavSessionRecorder.h"

namespace miniscratch
{

WavSessionRecorder::WavSessionRecorder()
{
    writerThread_.startThread(juce::Thread::Priority::normal);
}

WavSessionRecorder::~WavSessionRecorder()
{
    stopRecording();
    writerThread_.stopThread(2000);
}

bool WavSessionRecorder::startRecording(const juce::File& outputDirectory, double sampleRate, int numChannels)
{
    stopRecording();

    if (! outputDirectory.exists())
        outputDirectory.createDirectory();

    const auto stamp = juce::Time::getCurrentTime().formatted("%Y%m%d_%H%M%S");
    const auto outFile = outputDirectory.getNonexistentChildFile("session_" + stamp, ".wav", true);

    std::unique_ptr<juce::OutputStream> stream(outFile.createOutputStream());
    if (stream == nullptr)
        return false;

    juce::WavAudioFormat wavFormat;
    const auto opts = juce::AudioFormatWriterOptions()
                          .withSampleRate(sampleRate > 0.0 ? sampleRate : 48000.0)
                          .withNumChannels(std::max(1, numChannels))
                          .withBitsPerSample(24);
    auto writer = wavFormat.createWriterFor(stream, opts);
    if (writer == nullptr)
        return false;

    threadedWriter_ = std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(writer.release(), writerThread_, 65536);
    lastFile_ = outFile;
    activeWriter_.store(threadedWriter_.get(), std::memory_order_release);
    recording_.store(true, std::memory_order_release);
    return true;
}

void WavSessionRecorder::stopRecording()
{
    recording_.store(false, std::memory_order_release);
    activeWriter_.store(nullptr, std::memory_order_release);
    // Allow any in-flight audio callback to exit before flushing the threaded writer
    juce::Thread::sleep(20);
    threadedWriter_.reset();
}

juce::File WavSessionRecorder::getLastRecordedFile() const
{
    return lastFile_;
}

void WavSessionRecorder::pushAudioBlock(const float* const* channelData, int numChannels, int numSamples) noexcept
{
    if (! recording_.load(std::memory_order_acquire))
        return;

    if (auto* writer = activeWriter_.load(std::memory_order_acquire))
        writer->write(channelData, numSamples);
}

} // namespace miniscratch
