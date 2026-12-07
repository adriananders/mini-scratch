// SPDX-License-Identifier: GPL-3.0-or-later
// Compiled ONLY into the MiniScratch_Standalone target (never VST3/AU/AUv3/Tests!)
// so the Standalone Audio Config dialog can directly configure the live AudioDeviceManager
// and enable all 4+ hardware output channels for separate Main & Cue/PFL routing.

#include "MiniScratchProcessor.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace miniscratch
{
namespace
{
juce::AudioDeviceManager* fetchStandaloneDeviceManager() noexcept
{
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
        return &holder->deviceManager;
    return nullptr;
}

void persistStandaloneDeviceState() noexcept
{
    try
    {
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            holder->saveAudioDeviceState();
    }
    catch (const std::exception& e)
    {
        juce::Logger::writeToLog(juce::String("[StandaloneAudioHook] save error: ") + e.what());
    }
    catch (...)
    {
        juce::Logger::writeToLog("[StandaloneAudioHook] unknown save error");
    }
}

void configureSteamDeckStandaloneWindow() noexcept
{
    try
    {
        // Enter borderless 1280x800 fullscreen cleanly inside SteamOS Gaming Mode (Gamescope)
        const int numTop = juce::TopLevelWindow::getNumTopLevelWindows();
        for (int i = 0; i < numTop; ++i)
        {
            if (auto* docWin = dynamic_cast<juce::DocumentWindow*>(juce::TopLevelWindow::getTopLevelWindow(i)))
            {
                docWin->setUsingNativeTitleBar(false);
                docWin->setTitleBarHeight(0);
                docWin->setFullScreen(true);
                break;
            }
        }

        // Auto-activate all 4+ outputs on MixTrack Go Audio when plugged into Steam Deck USB-C
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
        {
            if (auto* dev = holder->deviceManager.getCurrentAudioDevice())
            {
                const int totalOuts = std::min(16, dev->getOutputChannelNames().size());
                const int activeOuts = dev->getActiveOutputChannels().countNumberOfSetBits();
                if (totalOuts >= 4 && activeOuts < totalOuts)
                {
                    auto setup = holder->deviceManager.getAudioDeviceSetup();
                    setup.useDefaultOutputChannels = false;
                    setup.outputChannels.clear();
                    setup.outputChannels.setRange(0, totalOuts, true);
                    (void) holder->deviceManager.setAudioDeviceSetup(setup, true);
                }
            }
        }
    }
    catch (const std::exception& e)
    {
        juce::Logger::writeToLog(juce::String("[StandaloneAudioHook] Steam Deck window setup error: ") + e.what());
    }
    catch (...)
    {
        juce::Logger::writeToLog("[StandaloneAudioHook] unknown Steam Deck window setup error");
    }
}

struct StandaloneAudioHookRegistrar
{
    StandaloneAudioHookRegistrar() noexcept
    {
        StandaloneAudioHost::getDeviceManager = &fetchStandaloneDeviceManager;
        StandaloneAudioHost::saveDeviceState = &persistStandaloneDeviceState;
        StandaloneAudioHost::configureSteamDeckWindow = &configureSteamDeckStandaloneWindow;
    }
};

const StandaloneAudioHookRegistrar gStandaloneAudioHookRegistrar {};
} // namespace
} // namespace miniscratch
