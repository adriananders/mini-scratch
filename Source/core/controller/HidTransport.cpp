// SPDX-License-Identifier: GPL-3.0-or-later
#include "HidTransport.h"

#if MINISCRATCH_HAS_HIDAPI
#include <hidapi.h>
#endif

#include <algorithm>
#include <array>
#include <chrono>

namespace miniscratch
{

namespace
{
constexpr uint16_t kVidNumarkInMusic = 0x15E4u;
constexpr uint16_t kVidGenericDiyHid = 0x2E8Au; // Raspberry Pi Pico / RP2040 DIY InnoFader

#if MINISCRATCH_HAS_HIDAPI
std::string wideToAscii(const wchar_t* ws)
{
    if (ws == nullptr)
        return {};
    std::string out;
    while (*ws != L'\0')
    {
        const wchar_t ch = *ws++;
        out.push_back((ch >= 32 && ch < 127) ? static_cast<char>(ch) : '?');
    }
    return out;
}
#endif
} // namespace

HidTransport::HidTransport(ControlEventQueue<2048>& eventQueue)
    : queue_(eventQueue)
{
#if MINISCRATCH_HAS_HIDAPI
    (void) hid_init();
#endif
}

HidTransport::~HidTransport()
{
    close();
}

std::vector<HidDeviceDescriptor> HidTransport::enumerateDevices()
{
    std::vector<HidDeviceDescriptor> out;
#if MINISCRATCH_HAS_HIDAPI
    (void) hid_init();
    hid_device_info* devs = hid_enumerate(0x0, 0x0);
    for (hid_device_info* cur = devs; cur != nullptr; cur = cur->next)
    {
        HidDeviceDescriptor d;
        d.vendorId = cur->vendor_id;
        d.productId = cur->product_id;
        d.usagePage = cur->usage_page;
        d.usage = cur->usage;
        if (cur->path != nullptr)
            d.path = cur->path;
        d.manufacturer = wideToAscii(cur->manufacturer_string);
        d.product = wideToAscii(cur->product_string);
        out.push_back(std::move(d));
    }
    hid_free_enumeration(devs);
#endif
    return out;
}

bool HidTransport::openDevice(uint16_t vendorId, uint16_t productId)
{
    close();
#if MINISCRATCH_HAS_HIDAPI
    hid_device_info* devs = hid_enumerate(vendorId, productId);
    std::string chosenPath;
    std::string chosenName;
    for (hid_device_info* cur = devs; cur != nullptr; cur = cur->next)
    {
        if (cur->path != nullptr)
        {
            chosenPath = cur->path;
            chosenName = wideToAscii(cur->product_string);
            break;
        }
    }
    hid_free_enumeration(devs);

    if (chosenPath.empty())
        return false;

    hid_device* handle = hid_open_path(chosenPath.c_str());
    if (handle == nullptr)
        return false;

    hidHandle_ = handle;
    connectedProduct_ = chosenName.empty() ? "USB HID Controller" : chosenName;
    running_.store(true, std::memory_order_release);
    ioThread_ = std::thread(&HidTransport::pollLoop, this);
    return true;
#else
    (void) vendorId;
    (void) productId;
    return false;
#endif
}

bool HidTransport::openFirstSupportedPortablismHid()
{
    if (openDevice(kVidNumarkInMusic, 0))
        return true;
    if (openDevice(kVidGenericDiyHid, 0))
        return true;
    return false;
}

void HidTransport::close()
{
    running_.store(false, std::memory_order_release);
    if (ioThread_.joinable())
        ioThread_.join();

#if MINISCRATCH_HAS_HIDAPI
    if (hidHandle_ != nullptr)
    {
        hid_close(static_cast<hid_device*>(hidHandle_));
        hidHandle_ = nullptr;
    }
#endif
    connectedProduct_.clear();
}

void HidTransport::pollLoop()
{
#if MINISCRATCH_HAS_HIDAPI
    std::array<uint8_t, 64> report {};
    auto* dev = static_cast<hid_device*>(hidHandle_);

    while (running_.load(std::memory_order_acquire))
    {
        // 2 ms timeout allows crisp 1 kHz hardware interrupt delivery & responsive shutdown
        const int bytesRead = hid_read_timeout(dev, report.data(), report.size(), 2);
        if (bytesRead > 0)
        {
            parseHidReport(report.data(), static_cast<size_t>(bytesRead));
        }
        else if (bytesRead < 0)
        {
            // Device disconnected; exit polling thread cleanly
            running_.store(false, std::memory_order_release);
            break;
        }
    }
#endif
}

void HidTransport::parseHidReport(const uint8_t* data, size_t len) noexcept
{
    if (data == nullptr || len == 0)
        return;

    const auto nowNs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());

    // Crossfader extraction
    if (reportMap_.crossfaderByteOffset >= 0)
    {
        const auto off = static_cast<size_t>(reportMap_.crossfaderByteOffset);
        float xf = lastCrossfader_;
        if (reportMap_.crossfaderIs16Bit && off + 1 < len)
        {
            const uint16_t raw16 = static_cast<uint16_t>(data[off])
                                   | static_cast<uint16_t>(static_cast<uint16_t>(data[off + 1]) << 8u);
            xf = static_cast<float>(raw16) / 65535.0f;
        }
        else if (off < len)
        {
            xf = static_cast<float>(data[off]) / 255.0f;
        }

        if (std::abs(xf - lastCrossfader_) > 0.001f)
        {
            lastCrossfader_ = xf;
            ControlEvent evt {};
            evt.timestampNs = nowNs;
            evt.deck = 0xFFu;
            evt.id = ControlId::CrossfaderPos;
            evt.floatValue = std::clamp(xf, 0.0f, 1.0f);
            (void) queue_.push(evt);
        }
    }

    // Capacitive Touch Gate
    if (reportMap_.touchByteOffset >= 0 && static_cast<size_t>(reportMap_.touchByteOffset) < len)
    {
        const bool touched = (data[static_cast<size_t>(reportMap_.touchByteOffset)] & reportMap_.touchBitMask) != 0;
        if (touched != lastTouch_)
        {
            lastTouch_ = touched;
            ControlEvent evt {};
            evt.timestampNs = nowNs;
            evt.deck = 0;
            evt.id = ControlId::JogTouch;
            evt.intValue = touched ? 1 : 0;
            (void) queue_.push(evt);
        }
    }

    // Relative Jog Delta (explicit two's-complement conversion from uint8_t, cert-str34-c safe)
    if (reportMap_.jogDeltaByteOffset >= 0 && static_cast<size_t>(reportMap_.jogDeltaByteOffset) < len)
    {
        const uint8_t rawByte = data[static_cast<size_t>(reportMap_.jogDeltaByteOffset)];
        const int32_t delta = (rawByte >= 128u)
                                  ? (static_cast<int32_t>(rawByte) - 256)
                                  : static_cast<int32_t>(rawByte);
        if (delta != 0)
        {
            ControlEvent evt {};
            evt.timestampNs = nowNs;
            evt.deck = 0;
            evt.id = ControlId::JogDeltaTicks;
            evt.intValue = delta;
            (void) queue_.push(evt);
        }
    }
}

} // namespace miniscratch
