// SPDX-License-Identifier: GPL-3.0-or-later
// MiniScratch Headless Appliance Daemon (`miniscratchd`)
// Compiles cleanly with ZERO X11 / Wayland / GUI dependencies for Raspberry Pi OS Lite
// (and also runs on macOS/Windows/Linux for headless CLI rigs & automated smoke testing).

#include "EmbeddedWebServer.h"
#include "core/controller/DirectMidiTransport.h"
#include "core/controller/HidTransport.h"
#include "core/controller/MixtrackGoMap.h"
#include "core/dsp/ScratchEngine.h"
#include "core/io/ConfigStore.h"
#include "core/io/CrateStore.h"
#include "core/io/SampleCache.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_core/juce_core.h>

#include <atomic>
#include <csignal>
#include <iostream>
#include <random>

namespace
{
std::atomic<bool> gRunning { true };

void signalHandler(int)
{
    gRunning.store(false, std::memory_order_release);
}

class HeadlessAudioBridge : public juce::AudioIODeviceCallback
{
public:
    explicit HeadlessAudioBridge(miniscratch::ScratchEngine& engine) : engine_(engine) {}

    void audioDeviceAboutToStart(juce::AudioIODevice* device) override
    {
        if (device != nullptr)
        {
            sampleRate_ = device->getCurrentSampleRate();
            engine_.prepare(sampleRate_, device->getCurrentBufferSizeSamples());
        }
    }

    void audioDeviceStopped() override {}

    void audioDeviceIOCallbackWithContext(const float* const* /*inputChannelData*/,
                                          int /*numInputChannels*/,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext&) override
    {
        if (numOutputChannels < 1 || outputChannelData == nullptr || numSamples <= 0)
            return;

        float* mainL = outputChannelData[0];
        float* mainR = (numOutputChannels >= 2) ? outputChannelData[1] : outputChannelData[0];
        // Mixtrack Go 4-channel soundcard: Ch 0-1 Main Out, Ch 2-3 Headphone PFL Out!
        float* pflL = (numOutputChannels >= 4) ? outputChannelData[2] : nullptr;
        float* pflR = (numOutputChannels >= 4) ? outputChannelData[3] : nullptr;

        engine_.renderBlock(mainL, mainR, numSamples, nullptr, 0, pflL, pflR);
    }

    [[nodiscard]] double getSampleRate() const noexcept { return sampleRate_; }

private:
    miniscratch::ScratchEngine& engine_;
    double sampleRate_ { 48000.0 };
};
struct HeadlessArgs
{
    juce::File libraryRoot { miniscratch::ConfigStore::getDefaultUserDataDir() };
    juce::File crateFile {};
    int webPort { 8080 };
    bool dryRunSmoke { false };
    juce::String preferredAudio { "Mixtrack Go" };
};

[[nodiscard]] HeadlessArgs parseHeadlessArgs(int argc, char* argv[])
{
    HeadlessArgs args {};
    for (int i = 1; i < argc; ++i)
    {
        const juce::String arg(argv[i]);
        if (arg == "--library" && i + 1 < argc)
            args.libraryRoot = juce::File::getCurrentWorkingDirectory().getChildFile(argv[++i]);
        else if (arg == "--crate" && i + 1 < argc)
            args.crateFile = juce::File::getCurrentWorkingDirectory().getChildFile(argv[++i]);
        else if (arg == "--port" && i + 1 < argc)
            args.webPort = juce::String(argv[++i]).getIntValue();
        else if (arg == "--audio-device" && i + 1 < argc)
            args.preferredAudio = argv[++i];
        else if (arg == "--smoke-test")
            args.dryRunSmoke = true;
    }
    return args;
}

[[nodiscard]] juce::File resolveHeadlessCrateFile(const HeadlessArgs& args, const miniscratch::AppConfig& config)
{
    if (args.crateFile != juce::File {})
        return args.crateFile;

    if (config.lastCratePath.isNotEmpty())
    {
        const juce::File remembered = juce::File::isAbsolutePath(config.lastCratePath)
                                          ? juce::File(config.lastCratePath)
                                          : args.libraryRoot.getChildFile(config.lastCratePath);
        if (remembered.existsAsFile())
            return remembered;
    }
    return args.libraryRoot.getChildFile(miniscratch::CrateStore::kDefaultCrateFileName);
}

void openHeadlessAudioDevice(juce::AudioDeviceManager& audioManager,
                             HeadlessAudioBridge& audioBridge,
                             miniscratch::ScratchEngine& engine,
                             const juce::String& preferredAudio)
{
    juce::String err = audioManager.initialise(0, 4, nullptr, true, preferredAudio);
    if (err.isNotEmpty())
        err = audioManager.initialise(0, 2, nullptr, true);

    if (err.isEmpty())
    {
        auto setup = audioManager.getAudioDeviceSetup();
        setup.sampleRate = 48000.0;
        setup.bufferSize = 128;
        (void) audioManager.setAudioDeviceSetup(setup, true);
        audioManager.addAudioCallback(&audioBridge);
        if (auto* dev = audioManager.getCurrentAudioDevice())
        {
            std::cout << "[miniscratchd] Audio active: " << dev->getName().toStdString()
                      << " @ " << dev->getCurrentSampleRate() << " Hz, "
                      << dev->getCurrentBufferSizeSamples() << " samples\n";
        }
        engine.triggerPflAudioCue(2, 1175.0f);
    }
    else
    {
        std::cerr << "[miniscratchd] Warning: No audio output device available (" << err.toStdString() << ")\n";
    }
}

struct HeadlessRuntime
{
    miniscratch::ScratchEngine& engine;
    miniscratch::SampleCache& sampleCache;
    miniscratch::CrateProject& crate;
    miniscratch::DirectMidiTransport& directMidi;
    const miniscratch::AppConfig& config;
    const miniscratch::LibraryScanResult& library;
    const HeadlessAudioBridge& audioBridge;
    const juce::File& cfgFile;
    const juce::File& crateDir;
    std::mt19937 rng { std::random_device {}() };
    int previewingIdx { -1 };
    int hotplugTicks { 0 };

    void loadCratePreset(int deckIdx, int presetIdx)
    {
        if (deckIdx < 0 || deckIdx > 1 || presetIdx < 0 || static_cast<size_t>(presetIdx) >= crate.presets.size())
            return;
        engine.stopPreview();
        previewingIdx = -1;
        const auto& preset = crate.presets[static_cast<size_t>(presetIdx)];
        if (auto sample = miniscratch::CrateStore::resolvePresetSample(preset, crateDir, sampleCache, 48000.0))
        {
            engine.deck(deckIdx).applyPreset(preset, sample);
            auto xf = engine.crossfader().getConfig();
            if (deckIdx == 0)
                xf.deck1UseCrossfader = preset.routeToCrossfader;
            else
                xf.cutBeat = preset.routeToCrossfader;
            engine.crossfader().setConfig(xf);
            engine.triggerPflAudioCue(1, deckIdx == 0 ? 1046.0f : 784.0f);
            std::cout << "[miniscratchd] Loaded Deck " << (deckIdx + 1) << " preset ["
                      << (presetIdx + 1) << "/" << crate.presets.size() << "]: "
                      << preset.name.toStdString() << "\n";
        }
    }

    void toggleCratePreview()
    {
        if (crate.presets.empty())
            return;
        const int idx = std::clamp(crate.selectedIndex, 0, static_cast<int>(crate.presets.size()) - 1);
        if (engine.isPreviewPlaying() && previewingIdx == idx)
        {
            engine.stopPreview();
            previewingIdx = -1;
            return;
        }
        const auto& preset = crate.presets[static_cast<size_t>(idx)];
        if (auto sample = miniscratch::CrateStore::resolvePresetSample(preset, crateDir, sampleCache, 48000.0))
        {
            const double startNorm = (preset.tempCueNorm >= 0.0) ? preset.tempCueNorm : 0.0;
            previewingIdx = idx;
            engine.startPreview(sample, startNorm);
            std::cout << "[miniscratchd] Previewing preset [" << (idx + 1) << "/" << crate.presets.size()
                      << "]: " << preset.name.toStdString() << "\n";
        }
    }

    void toggleRecording(bool logPaths)
    {
        if (engine.recorder().isRecording())
        {
            engine.recorder().stopRecording();
            engine.triggerPflAudioCue(2, 660.0f);
            if (logPaths)
            {
                std::cout << "[miniscratchd] Saved WAV: "
                          << engine.recorder().getLastRecordedFile().getFullPathName().toStdString() << "\n";
            }
        }
        else if (engine.recorder().startRecording(library.recordingsDir, audioBridge.getSampleRate(), 2))
        {
            engine.triggerPflAudioCue(1, 1320.0f);
            if (logPaths)
                std::cout << "[miniscratchd] Recording 24-bit WAV...\n";
        }
    }

    void loadRandomPresetToDeck0()
    {
        if (crate.presets.empty())
            return;
        std::uniform_int_distribution<int> dist(0, static_cast<int>(crate.presets.size()) - 1);
        crate.selectedIndex = dist(rng);
        loadCratePreset(0, crate.selectedIndex);
    }

    [[nodiscard]] juce::String buildStatusJson() const
    {
        auto obj = std::make_unique<juce::DynamicObject>();
        obj->setProperty("device", directMidi.getConnectedDeviceName());
        auto d1 = engine.deck(0).getCurrentSampleShared();
        auto d2 = engine.deck(1).getCurrentSampleShared();
        obj->setProperty("deck1", d1 ? d1->name : "Empty");
        obj->setProperty("deck2", d2 ? d2->name : "Empty");
        obj->setProperty("recording", engine.recorder().isRecording());
        obj->setProperty("crateName", crate.name);
        obj->setProperty("selectedPresetIndex", crate.selectedIndex);
        obj->setProperty("previewPlaying", engine.isPreviewPlaying());
        juce::Array<juce::var> presetNames;
        for (const auto& p : crate.presets)
            presetNames.add(p.name);
        obj->setProperty("cratePresets", presetNames);
        obj->setProperty("config", juce::JSON::parse(miniscratch::ConfigStore::toJsonString(engine.exportConfig())));
        return juce::JSON::toString(juce::var(obj.release()), true);
    }

    void handleWebAction(const juce::String& action, int index)
    {
        const bool validIdx = (index >= 0 && static_cast<size_t>(index) < crate.presets.size());
        if (action == "toggle_rec")
        {
            toggleRecording(false);
        }
        else if (action == "random_sample")
        {
            loadRandomPresetToDeck0();
        }
        else if (action == "preview")
        {
            if (validIdx)
                crate.selectedIndex = index;
            toggleCratePreview();
        }
        else if (action == "cal_left" || action == "cal_right")
        {
            const bool isLeft = (action == "cal_left");
            if (isLeft)
                engine.crossfader().calibrateLeftEndpoint();
            else
                engine.crossfader().calibrateRightEndpoint();
            (void) miniscratch::ConfigStore::saveToFile(cfgFile, engine.exportConfig());
            engine.triggerPflAudioCue(isLeft ? 1 : 2, 988.0f);
        }
        else if (validIdx && (action == "load_sample" || action == "load_beat"))
        {
            crate.selectedIndex = index;
            loadCratePreset(action == "load_sample" ? 0 : 1, crate.selectedIndex);
        }
    }

    void tickDaemon()
    {
        directMidi.syncHardwareLeds(engine.getLedState());

        if (engine.consumePendingRecordToggle())
            toggleRecording(true);
        if (engine.consumePendingRandomSample())
            loadRandomPresetToDeck0();

        const int browseDelta = engine.consumePendingBrowseDelta();
        if (browseDelta != 0 && ! crate.presets.empty())
        {
            const int n = static_cast<int>(crate.presets.size());
            crate.selectedIndex = ((crate.selectedIndex + browseDelta) % n + n) % n;
            engine.stopPreview();
            previewingIdx = -1;
            std::cout << "[miniscratchd] Crate [" << (crate.selectedIndex + 1) << "/" << n << "]: "
                      << crate.presets[static_cast<size_t>(crate.selectedIndex)].name.toStdString() << "\n";
        }

        if (engine.consumePendingBrowsePush())
            toggleCratePreview();

        const int loadDeck = engine.consumePendingLoadDeck();
        if ((loadDeck == 0 || loadDeck == 1) && ! crate.presets.empty())
            loadCratePreset(loadDeck, crate.selectedIndex);

        if (++hotplugTicks >= 15)
        {
            hotplugTicks = 0;
            if (directMidi.pollHotPlug(config.preferredMidiDevice, true, true))
            {
                std::cout << "[miniscratchd] Hot-plugged (demo mode disabled): "
                          << directMidi.getConnectedDeviceName().toStdString() << "\n";
                engine.triggerPflAudioCue(2, 1320.0f);
            }
        }
    }
};
} // namespace

int main(int argc, char* argv[])
{
    try
    {
        juce::ScopedJuceInitialiser_GUI juceInit;
        std::signal(SIGINT, signalHandler);
        std::signal(SIGTERM, signalHandler);

        const auto args = parseHeadlessArgs(argc, argv);

        // 1. Load SC500-style miniscratch.json config + Virtual Crate project (shared format with Desktop/iOS!)
        const auto cfgFile = args.libraryRoot.getChildFile("miniscratch.json");
        const miniscratch::AppConfig config = miniscratch::ConfigStore::loadFromFile(cfgFile);
        if (! cfgFile.existsAsFile() && ! args.dryRunSmoke)
            (void) miniscratch::ConfigStore::saveToFile(cfgFile, config);

        const juce::File crateFile = resolveHeadlessCrateFile(args, config);
        std::cout << "[miniscratchd] MiniScratch Headless Appliance v" << MINISCRATCH_VERSION_STRING << "\n"
                  << "[miniscratchd] Library root: " << args.libraryRoot.getFullPathName().toStdString() << "\n"
                  << "[miniscratchd] Virtual crate: " << crateFile.getFullPathName().toStdString() << "\n";

        miniscratch::CrateProject crate = crateFile.existsAsFile()
                                              ? miniscratch::CrateStore::loadFromFile(crateFile)
                                              : miniscratch::CrateStore::createDefaultStarterCrate();
        if (! crateFile.existsAsFile() && ! args.dryRunSmoke)
            (void) miniscratch::CrateStore::saveToFile(crateFile, crate);

        const auto library = miniscratch::ConfigStore::scanLibraryRoot(args.libraryRoot);
        miniscratch::SampleCache sampleCache;

        // 2. Prepare Real-Time Engine, transports, and runtime coordinator
        miniscratch::ScratchEngine engine;
        engine.prepare(48000.0, 128);
        engine.applyConfig(config);
        if (crate.hasSharedConfig)
        {
            miniscratch::CrateStore::applySharedConfig(engine, crate.sharedConfig);
            std::cout << "[miniscratchd] Applied saved Main Shared Config from crate '"
                      << crate.name.toStdString() << "'\n";
        }
        engine.loadDefaultStarterSamples();

        miniscratch::MixtrackGoMap hwMap;
        const auto mapFile = args.libraryRoot.getChildFile("mixtrack_go_map.json");
        if (mapFile.existsAsFile())
            hwMap.loadProfileJson(mapFile);

        miniscratch::DirectMidiTransport directMidi(hwMap, engine.hardwareEventQueue());
        miniscratch::HidTransport hidTransport(engine.hardwareEventQueue());
        juce::AudioDeviceManager audioManager;
        HeadlessAudioBridge audioBridge(engine);

        const juce::File crateDir = crateFile.getParentDirectory();
        HeadlessRuntime rt { engine, sampleCache, crate, directMidi, config, library, audioBridge, cfgFile, crateDir };

        if (! crate.presets.empty())
        {
            const int maxIdx = static_cast<int>(crate.presets.size()) - 1;
            rt.loadCratePreset(0, std::clamp(crate.activeDeckPresets[0], 0, maxIdx));
            if (crate.presets.size() > 1)
                rt.loadCratePreset(1, std::clamp(crate.activeDeckPresets[1], 0, maxIdx));
        }
        if (crate.hasSharedConfig)
            miniscratch::CrateStore::applySharedConfig(engine, crate.sharedConfig);

        if (args.dryRunSmoke)
        {
            std::array<float, 128> outL {};
            std::array<float, 128> outR {};
            for (int b = 0; b < 10; ++b)
                engine.renderBlock(outL.data(), outR.data(), 128);
            std::cout << "[miniscratchd] --smoke-test passed cleanly!\n";
            return 0;
        }

        // 3. Open Hardware Transports, 4-Ch Audio Device, and Companion Web UI
        (void) hidTransport.openFirstSupportedPortablismHid();
        if (directMidi.openAuto(config.preferredMidiDevice, true, true))
            std::cout << "[miniscratchd] Controller connected: "
                      << directMidi.getConnectedDeviceName().toStdString() << "\n";
        else
            std::cout << "[miniscratchd] Waiting for Numark Mixtrack Go on USB/BLE...\n";

        openHeadlessAudioDevice(audioManager, audioBridge, engine, args.preferredAudio);

        miniscratch::EmbeddedWebServer::Callbacks webCb;
        webCb.getStatusJson = [&]() { return rt.buildStatusJson(); };
        webCb.applyConfigJson = [&](const juce::String& jsonBody) {
            const auto updated = miniscratch::ConfigStore::fromJsonString(jsonBody);
            engine.applyConfig(updated);
            (void) miniscratch::ConfigStore::saveToFile(cfgFile, updated);
        };
        webCb.triggerAction = [&](const juce::String& action, int index) { rt.handleWebAction(action, index); };

        miniscratch::EmbeddedWebServer webServer(args.webPort, std::move(webCb));
        if (config.enableWebUi && webServer.start())
            std::cout << "[miniscratchd] Companion Web UI listening on http://0.0.0.0:" << args.webPort << "\n";

        // 4. Main 30 Hz Daemon Loop
        while (gRunning.load(std::memory_order_acquire))
        {
            rt.tickDaemon();
            juce::Thread::sleep(33);
        }

        webServer.stop();
        audioManager.removeAudioCallback(&audioBridge);
        audioManager.closeAudioDevice();
        directMidi.close();
        hidTransport.close();
        std::cout << "[miniscratchd] Shutdown complete.\n";
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "[miniscratchd] Fatal error: " << e.what() << "\n";
        return 1;
    }
    catch (...)
    {
        std::cerr << "[miniscratchd] Unknown fatal error.\n";
        return 1;
    }
}
