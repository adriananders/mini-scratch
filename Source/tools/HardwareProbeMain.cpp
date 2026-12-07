// SPDX-License-Identifier: GPL-3.0-or-later
// Phase 0 Hardware Probe CLI (`miniscratch_probe`)
// Run with your Numark Mixtrack Go connected over USB-C (or BLE-MIDI) to:
//   1. Enumerate Audio, MIDI, and USB HID descriptors (VID/PID/UsagePage)
//   2. Transmit Numark/Serato SysEx state-dump handshakes
//   3. Log raw MIDI hex bytes + decoded MiniScratch ControlEvents + jog tick totals
//   4. Export a starter `mixtrack_go_map.json` profile for runtime overrides

#include "core/controller/HidTransport.h"
#include "core/controller/MixtrackGoMap.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_core/juce_core.h>

#include <atomic>
#include <csignal>
#include <iomanip>
#include <iostream>
#include <memory>
#include <vector>

namespace
{
std::atomic<bool> gKeepRunning { true };

void handleSignal(int)
{
    gKeepRunning.store(false, std::memory_order_release);
}

class ProbeMidiLogger : public juce::MidiInputCallback
{
public:
    explicit ProbeMidiLogger(miniscratch::MixtrackGoMap& map) : map_(map) {}

    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& msg) override
    {
        const auto* raw = msg.getRawData();
        const int sz = msg.getRawDataSize();

        std::cout << "[MIDI][" << (source ? source->getName().toStdString() : "?") << "] ";
        for (int i = 0; i < sz; ++i)
        {
            std::cout << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
                      << static_cast<int>(raw[i]) << " ";
        }
        std::cout << std::dec << " | " << msg.getDescription().toStdString();

        miniscratch::ControlEvent evt {};
        if (map_.translateHardwareMidi(msg, 0, evt))
        {
            std::cout << "  ==> Mapped id=" << static_cast<int>(evt.id)
                      << " deck=" << static_cast<int>(evt.deck)
                      << " int=" << evt.intValue
                      << " flt=" << std::fixed << std::setprecision(3) << evt.floatValue;
            if (evt.id == miniscratch::ControlId::JogDeltaTicks)
            {
                const int total = jogTickAccumulator_.fetch_add(evt.intValue) + evt.intValue;
                std::cout << "  (cumulativeJogTicks=" << total << ")";
            }
        }
        else
        {
            std::cout << "  (unmapped - capture this byte for mixtrack_go_map.json!)";
        }
        std::cout << "\n" << std::flush;
    }

private:
    miniscratch::MixtrackGoMap& map_;
    std::atomic<int> jogTickAccumulator_ { 0 };
};
struct ProbeArgs
{
    bool dumpOnly { false };
    int runSeconds { 0 };
    juce::File exportJsonPath {};
};

[[nodiscard]] ProbeArgs parseProbeArgs(int argc, char* argv[])
{
    ProbeArgs args {};
    for (int i = 1; i < argc; ++i)
    {
        const juce::String arg(argv[i]);
        if (arg == "--dump-only" || arg == "-d")
            args.dumpOnly = true;
        else if (arg == "--duration" && i + 1 < argc)
            args.runSeconds = juce::String(argv[++i]).getIntValue();
        else if (arg == "--export-json" && i + 1 < argc)
            args.exportJsonPath = juce::File::getCurrentWorkingDirectory().getChildFile(argv[++i]);
    }
    return args;
}

void printHardwareInventory(const juce::Array<juce::MidiDeviceInfo>& midiIns,
                            const juce::Array<juce::MidiDeviceInfo>& midiOuts)
{
    juce::AudioDeviceManager adm;
    std::cout << "--- Audio Devices ---\n";
    for (auto* type : adm.getAvailableDeviceTypes())
    {
        type->scanForDevices();
        for (const auto& name : type->getDeviceNames(false))
            std::cout << "  [AUDIO][" << type->getTypeName().toStdString() << "] " << name.toStdString() << "\n";
    }

    std::cout << "\n--- MIDI Inputs (" << midiIns.size() << ") ---\n";
    for (const auto& d : midiIns)
        std::cout << "  [MIDI-IN]  " << d.name.toStdString() << " (id: " << d.identifier.toStdString() << ")\n";

    std::cout << "\n--- MIDI Outputs (" << midiOuts.size() << ") ---\n";
    for (const auto& d : midiOuts)
        std::cout << "  [MIDI-OUT] " << d.name.toStdString() << " (id: " << d.identifier.toStdString() << ")\n";

    const auto hidDevs = miniscratch::HidTransport::enumerateDevices();
    std::cout << "\n--- USB HID Devices (" << hidDevs.size() << ") ---\n";
    for (const auto& h : hidDevs)
    {
        const bool isNumark = (h.vendorId == 0x15E4u);
        std::cout << (isNumark ? " * [NUMARK-HID] " : "   [HID] ")
                  << "VID=0x" << std::hex << std::setw(4) << std::setfill('0') << h.vendorId
                  << " PID=0x" << std::setw(4) << h.productId
                  << " UsagePage=0x" << std::setw(4) << h.usagePage
                  << " Usage=0x" << std::setw(4) << h.usage << std::dec
                  << " | " << h.manufacturer << " - " << h.product << "\n";
    }
}

void runMidiProbeSession(miniscratch::MixtrackGoMap& hwMap,
                         const juce::Array<juce::MidiDeviceInfo>& midiIns,
                         const juce::Array<juce::MidiDeviceInfo>& midiOuts,
                         int runSeconds)
{
    ProbeMidiLogger logger(hwMap);
    std::vector<std::unique_ptr<juce::MidiInput>> openIns;
    for (const auto& d : midiIns)
    {
        if (auto in = juce::MidiInput::openDevice(d.identifier, &logger))
        {
            in->start();
            std::cout << "\nListening on MIDI-IN: " << d.name.toStdString() << "\n";
            openIns.push_back(std::move(in));
        }
    }

    for (const auto& d : midiOuts)
    {
        if (d.name.containsIgnoreCase("Mixtrack") || d.name.containsIgnoreCase("Numark") || d.name.containsIgnoreCase("DJ2GO2"))
        {
            if (auto out = juce::MidiOutput::openDevice(d.identifier))
            {
                std::cout << "Sending Numark/Serato SysEx status dump to: " << d.name.toStdString() << "\n";
                for (const auto& sysex : miniscratch::MixtrackGoMap::buildInitHandshakeMessages())
                    out->sendMessageNow(sysex);
            }
        }
    }

    std::cout << "\nMove jog wheels (1 full turn to measure intervalsPerRev!), crossfader, pads, and buttons.\n"
              << "Press Ctrl+C to exit.\n\n"
              << std::flush;

    int elapsedMs = 0;
    while (gKeepRunning.load(std::memory_order_acquire))
    {
        juce::Thread::sleep(50);
        elapsedMs += 50;
        if (runSeconds > 0 && elapsedMs >= runSeconds * 1000)
            break;
    }

    for (auto& in : openIns)
        in->stop();

    std::cout << "\nProbe stopped cleanly.\n";
}
} // namespace

int main(int argc, char* argv[])
{
    try
    {
        juce::ScopedJuceInitialiser_GUI juceInit;
        std::signal(SIGINT, handleSignal);
        std::signal(SIGTERM, handleSignal);

        const auto args = parseProbeArgs(argc, argv);

        std::cout << "=================================================================\n"
                  << " MiniScratch Phase 0 Hardware Probe (v" << MINISCRATCH_VERSION_STRING << ")\n"
                  << "=================================================================\n\n";

        const auto midiIns = juce::MidiInput::getAvailableDevices();
        const auto midiOuts = juce::MidiOutput::getAvailableDevices();
        printHardwareInventory(midiIns, midiOuts);

        miniscratch::MixtrackGoMap hwMap;
        if (args.exportJsonPath != juce::File() && hwMap.saveProfileJson(args.exportJsonPath))
            std::cout << "\nExported default Mixtrack Go profile to: " << args.exportJsonPath.getFullPathName().toStdString() << "\n";

        if (args.dumpOnly)
        {
            std::cout << "\n--dump-only complete.\n";
            return 0;
        }

        runMidiProbeSession(hwMap, midiIns, midiOuts, args.runSeconds);
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "[miniscratch_probe] Fatal error: " << e.what() << "\n";
        return 1;
    }
    catch (...)
    {
        std::cerr << "[miniscratch_probe] Unknown fatal error.\n";
        return 1;
    }
}
