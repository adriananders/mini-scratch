// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../controller/ControlEvent.h"
#include "../dsp/BattleCrossfader.h"
#include "../dsp/VinylPhysicsEngine.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace miniscratch
{

// Human-editable SC500-style configuration (`miniscratch.json`) + USB Library Scanner.
struct AppConfig
{
    BattleCrossfader::Config crossfader {};
    VinylPhysicsEngine::Config vinyl {};
    DeckTopology topology { DeckTopology::PortablismSplit };
    InputMode inputMode { InputMode::MidiDawRecord };
    bool flipMode { false };
    double pitchRangePercent { 100.0 }; // ±8, ±16, ±50, ±100 (SC500 default)
    juce::String preferredAudioDevice { "Mixtrack Go" };
    juce::String preferredMidiDevice { "Mixtrack Go" };
    juce::String lastCratePath {}; // Absolute path to the last opened/saved .mscratch.json Virtual Crate
    int webUiPort { 8080 };
    bool enableWebUi { true };
};

struct LibraryScanResult
{
    juce::File rootDir;
    std::vector<juce::File> samples;    // /samples/
    std::vector<juce::File> beats;      // /beats/
    std::vector<juce::File> stems;      // /stems/
    juce::File recordingsDir;           // /recordings/
};

class ConfigStore
{
public:
    static AppConfig loadFromFile(const juce::File& jsonFile);
    static bool saveToFile(const juce::File& jsonFile, const AppConfig& cfg);
    static juce::String toJsonString(const AppConfig& cfg);
    static AppConfig fromJsonString(const juce::String& jsonText);

    // Scans SC500-style directory layout (/samples, /beats, /stems, /recordings)
    static LibraryScanResult scanLibraryRoot(const juce::File& rootDir);

    static juce::File getDefaultUserDataDir();

    // Persist & reload the last opened/saved Virtual Crate path (shared by Standalone & Headless!)
    [[nodiscard]] static juce::File getLastCrateFile(const juce::File& configFile = {});
    static bool saveLastCrateFile(const juce::File& crateFile, const juce::File& configFile = {});
};

} // namespace miniscratch
