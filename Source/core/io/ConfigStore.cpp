// SPDX-License-Identifier: GPL-3.0-or-later
#include "ConfigStore.h"

#include <algorithm>

namespace miniscratch
{

namespace
{
bool isSupportedAudioOrStem(const juce::File& f)
{
    if (f.isDirectory())
        return f.getFileName().endsWithIgnoreCase(".stems")
               || f.getChildFile("vocals.wav").existsAsFile();

    const auto ext = f.getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".aif" || ext == ".aiff"
           || ext == ".mp3" || ext == ".flac" || ext == ".ogg";
}

void collectFolderEntries(const juce::File& dir, std::vector<juce::File>& out)
{
    if (! dir.isDirectory())
        return;

    juce::Array<juce::File> found;
    dir.findChildFiles(found, juce::File::findFilesAndDirectories, false);
    for (const auto& f : found)
    {
        if (f.getFileName().startsWith("."))
            continue;
        if (isSupportedAudioOrStem(f))
            out.push_back(f);
    }

    std::sort(out.begin(), out.end(), [](const juce::File& a, const juce::File& b) {
        return a.getFileName().compareNatural(b.getFileName()) < 0;
    });
}
} // namespace

juce::String ConfigStore::toJsonString(const AppConfig& cfg)
{
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("cutInLag", static_cast<double>(cfg.crossfader.cutInLag));
    obj->setProperty("calMin", static_cast<double>(cfg.crossfader.calMin));
    obj->setProperty("calMax", static_cast<double>(cfg.crossfader.calMax));
    obj->setProperty("declickMs", static_cast<double>(cfg.crossfader.declickMs));
    obj->setProperty("curveMode", static_cast<int>(cfg.crossfader.curveMode));
    obj->setProperty("hamster", cfg.crossfader.hamster);
    obj->setProperty("mixMode", cfg.crossfader.mixMode);
    obj->setProperty("deck1UseCrossfader", cfg.crossfader.deck1UseCrossfader);
    obj->setProperty("cutBeat", cfg.crossfader.cutBeat);
    obj->setProperty("faderStart", cfg.crossfader.faderStart);

    obj->setProperty("intervalsPerRev", cfg.vinyl.intervalsPerRev);
    obj->setProperty("baseRpm", cfg.vinyl.baseRpm);
    obj->setProperty("slipmatTightness", cfg.vinyl.slipmatTightness);
    obj->setProperty("startTimeSec", cfg.vinyl.startTimeSec);
    obj->setProperty("brakeTimeSec", cfg.vinyl.brakeTimeSec);
    obj->setProperty("driftClampMs", cfg.vinyl.driftClampMs);
    obj->setProperty("jogReverse", cfg.vinyl.jogReverse);

    obj->setProperty("topology", static_cast<int>(cfg.topology));
    obj->setProperty("inputMode", static_cast<int>(cfg.inputMode));
    obj->setProperty("flipMode", cfg.flipMode);
    obj->setProperty("pitchRangePercent", cfg.pitchRangePercent);
    obj->setProperty("preferredAudioDevice", cfg.preferredAudioDevice);
    obj->setProperty("preferredMidiDevice", cfg.preferredMidiDevice);
    obj->setProperty("lastCratePath", cfg.lastCratePath);
    obj->setProperty("webUiPort", cfg.webUiPort);
    obj->setProperty("enableWebUi", cfg.enableWebUi);

    return juce::JSON::toString(juce::var(obj.release()), false);
}

AppConfig ConfigStore::fromJsonString(const juce::String& jsonText)
{
    AppConfig cfg {};
    const auto parsed = juce::JSON::parse(jsonText);
    const auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return cfg;

    auto readDouble = [&](const char* key, double fallback) {
        return obj->hasProperty(key) ? static_cast<double>(obj->getProperty(key)) : fallback;
    };
    auto readBool = [&](const char* key, bool fallback) {
        return obj->hasProperty(key) ? static_cast<bool>(obj->getProperty(key)) : fallback;
    };
    auto readInt = [&](const char* key, int fallback) {
        return obj->hasProperty(key) ? static_cast<int>(obj->getProperty(key)) : fallback;
    };

    cfg.crossfader.cutInLag = static_cast<float>(readDouble("cutInLag", cfg.crossfader.cutInLag));
    cfg.crossfader.calMin = static_cast<float>(readDouble("calMin", cfg.crossfader.calMin));
    cfg.crossfader.calMax = static_cast<float>(readDouble("calMax", cfg.crossfader.calMax));
    cfg.crossfader.declickMs = static_cast<float>(readDouble("declickMs", cfg.crossfader.declickMs));
    cfg.crossfader.curveMode = static_cast<BattleCrossfader::CurveMode>(
        std::clamp(readInt("curveMode", 0), 0, 2));
    cfg.crossfader.hamster = readBool("hamster", cfg.crossfader.hamster);
    cfg.crossfader.mixMode = obj->hasProperty("mixMode")
                                 ? readBool("mixMode", cfg.crossfader.mixMode)
                                 : readBool("dualSideCut", cfg.crossfader.mixMode);
    cfg.crossfader.deck1UseCrossfader = readBool("deck1UseCrossfader", cfg.crossfader.deck1UseCrossfader);
    cfg.crossfader.cutBeat = readBool("cutBeat", cfg.crossfader.cutBeat);
    cfg.crossfader.faderStart = readBool("faderStart", cfg.crossfader.faderStart);

    cfg.vinyl.intervalsPerRev = readDouble("intervalsPerRev", cfg.vinyl.intervalsPerRev);
    cfg.vinyl.baseRpm = readDouble("baseRpm", cfg.vinyl.baseRpm);
    cfg.vinyl.slipmatTightness = readDouble("slipmatTightness", cfg.vinyl.slipmatTightness);
    cfg.vinyl.startTimeSec = readDouble("startTimeSec", cfg.vinyl.startTimeSec);
    cfg.vinyl.brakeTimeSec = readDouble("brakeTimeSec", cfg.vinyl.brakeTimeSec);
    cfg.vinyl.driftClampMs = readDouble("driftClampMs", cfg.vinyl.driftClampMs);
    cfg.vinyl.jogReverse = readBool("jogReverse", cfg.vinyl.jogReverse);

    cfg.topology = static_cast<DeckTopology>(std::clamp(readInt("topology", 0), 0, 1));
    cfg.inputMode = static_cast<InputMode>(std::clamp(readInt("inputMode", 0), 0, 1));
    cfg.flipMode = readBool("flipMode", cfg.flipMode);
    cfg.pitchRangePercent = readDouble("pitchRangePercent", cfg.pitchRangePercent);
    if (obj->hasProperty("preferredAudioDevice"))
        cfg.preferredAudioDevice = obj->getProperty("preferredAudioDevice").toString();
    if (obj->hasProperty("preferredMidiDevice"))
        cfg.preferredMidiDevice = obj->getProperty("preferredMidiDevice").toString();
    if (obj->hasProperty("lastCratePath"))
        cfg.lastCratePath = obj->getProperty("lastCratePath").toString();
    cfg.webUiPort = std::clamp(readInt("webUiPort", 8080), 1024, 65535);
    cfg.enableWebUi = readBool("enableWebUi", cfg.enableWebUi);

    return cfg;
}

AppConfig ConfigStore::loadFromFile(const juce::File& jsonFile)
{
    if (! jsonFile.existsAsFile())
        return {};
    return fromJsonString(jsonFile.loadFileAsString());
}

bool ConfigStore::saveToFile(const juce::File& jsonFile, const AppConfig& cfg)
{
    if (! jsonFile.getParentDirectory().exists())
        jsonFile.getParentDirectory().createDirectory();
    return jsonFile.replaceWithText(toJsonString(cfg));
}

LibraryScanResult ConfigStore::scanLibraryRoot(const juce::File& rootDir)
{
    LibraryScanResult res;
    res.rootDir = rootDir;
    res.recordingsDir = rootDir.getChildFile("recordings");

    collectFolderEntries(rootDir.getChildFile("samples"), res.samples);
    collectFolderEntries(rootDir.getChildFile("beats"), res.beats);
    collectFolderEntries(rootDir.getChildFile("stems"), res.stems);

    // Also allow dropping audio files directly into root if subfolders aren't used
    if (res.samples.empty() && rootDir.isDirectory())
        collectFolderEntries(rootDir, res.samples);

    return res;
}

juce::File ConfigStore::getDefaultUserDataDir()
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("MiniScratch");
    if (! dir.exists())
        dir.createDirectory();
    return dir;
}

juce::File ConfigStore::getLastCrateFile(const juce::File& configFile)
{
    const auto cfgFile = (configFile != juce::File {})
                             ? configFile
                             : getDefaultUserDataDir().getChildFile("miniscratch.json");
    if (! cfgFile.existsAsFile())
        return {};

    const auto cfg = loadFromFile(cfgFile);
    if (cfg.lastCratePath.isEmpty())
        return {};
    return juce::File(cfg.lastCratePath);
}

bool ConfigStore::saveLastCrateFile(const juce::File& crateFile, const juce::File& configFile)
{
    if (crateFile == juce::File {})
        return false;

    const auto cfgFile = (configFile != juce::File {})
                             ? configFile
                             : getDefaultUserDataDir().getChildFile("miniscratch.json");
    AppConfig cfg = cfgFile.existsAsFile() ? loadFromFile(cfgFile) : AppConfig {};
    cfg.lastCratePath = crateFile.getFullPathName();
    return saveToFile(cfgFile, cfg);
}

} // namespace miniscratch
