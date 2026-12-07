// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ControlEventQueue.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

namespace miniscratch
{

struct HidDeviceDescriptor
{
    uint16_t vendorId { 0 };
    uint16_t productId { 0 };
    uint16_t usagePage { 0 };
    uint16_t usage { 0 };
    std::string path;
    std::string manufacturer;
    std::string product;
};

// Qt-free USB HID transport inspired by Mixxx's src/controllers/hid/ (HidDevice + HidIoThread).
// Runs a dedicated 1 kHz non-blocking hidapi polling thread pushing timestamped ControlEvents
// into the lock-free SPSC queue. Supports Numark/inMusic vendor HID endpoints, Shinobi Fader M,
// and custom DIY RP2040/Teensy InnoFader USB-HID battle faders.
class HidTransport
{
public:
    explicit HidTransport(ControlEventQueue<2048>& eventQueue);
    ~HidTransport();

    HidTransport(const HidTransport&) = delete;
    HidTransport& operator=(const HidTransport&) = delete;

    // Enumerate all connected HID devices (used by Phase 0 Hardware Probe & auto-connect)
    [[nodiscard]] static std::vector<HidDeviceDescriptor> enumerateDevices();

    // Open by VID/PID (pid == 0 matches first device for vendorId)
    bool openDevice(uint16_t vendorId, uint16_t productId = 0);
    bool openFirstSupportedPortablismHid();
    void close();

    [[nodiscard]] bool isOpen() const noexcept { return running_.load(std::memory_order_acquire); }
    [[nodiscard]] const std::string& getConnectedProductName() const noexcept { return connectedProduct_; }

    // Configure simple byte-offset report mapping for custom HID faders / vendor reports
    struct ReportMapping
    {
        int crossfaderByteOffset { 1 };   // Byte offset of fader position (0..255 or 16-bit LE)
        bool crossfaderIs16Bit { false };
        int jogDeltaByteOffset { 2 };     // Signed 8-bit jog delta byte (-1 = unused)
        int touchByteOffset { 3 };        // Bitmask byte for capacitive touch (-1 = unused)
        uint8_t touchBitMask { 0x01u };
    };
    void setReportMapping(const ReportMapping& m) noexcept { reportMap_ = m; }

private:
    void pollLoop();
    void parseHidReport(const uint8_t* data, size_t len) noexcept;

    ControlEventQueue<2048>& queue_;
    void* hidHandle_ { nullptr }; // Opaque hid_device* (avoids leaking hidapi.h in public headers)
    std::atomic<bool> running_ { false };
    std::thread ioThread_;
    std::string connectedProduct_;
    ReportMapping reportMap_ {};
    float lastCrossfader_ { -1.0f };
    bool lastTouch_ { false };
};

} // namespace miniscratch
