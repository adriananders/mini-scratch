// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../core/dsp/ScratchEngine.h"
#include "../core/io/ConfigStore.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <memory>
#include <thread>

namespace miniscratch
{

// Lightweight zero-dependency embedded HTTP companion server (`http://miniscratch.local:8080`)
// for configuring the headless Raspberry Pi appliance from any phone or laptop browser.
class EmbeddedWebServer
{
public:
    struct Callbacks
    {
        std::function<juce::String()> getStatusJson;
        std::function<void(const juce::String& jsonBody)> applyConfigJson;
        std::function<void(const juce::String& action, int index)> triggerAction;
    };

    EmbeddedWebServer(int port, Callbacks callbacks);
    ~EmbeddedWebServer();

    EmbeddedWebServer(const EmbeddedWebServer&) = delete;
    EmbeddedWebServer& operator=(const EmbeddedWebServer&) = delete;

    bool start();
    void stop();
    [[nodiscard]] bool isRunning() const noexcept { return running_.load(std::memory_order_acquire); }

private:
    void serverLoop();
    void handleClient(std::unique_ptr<juce::StreamingSocket> client);
    static juce::String buildIndexHtml();

    int port_ { 8080 };
    Callbacks callbacks_;
    std::unique_ptr<juce::StreamingSocket> listenSocket_;
    std::atomic<bool> running_ { false };
    std::thread thread_;
};

} // namespace miniscratch
