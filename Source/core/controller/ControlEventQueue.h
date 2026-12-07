// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ControlEvent.h"

#include <array>
#include <atomic>
#include <cstddef>

namespace miniscratch
{

// Lock-free Single-Producer Single-Consumer ring buffer for hardware I/O -> audio thread.
// Zero allocations, zero mutexes, power-of-two capacity.
template <size_t Capacity = 2048>
class ControlEventQueue
{
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");

public:
    bool push(const ControlEvent& evt) noexcept
    {
        const size_t w = writeIndex_.load(std::memory_order_relaxed);
        const size_t nextW = (w + 1) & kMask;
        if (nextW == readIndex_.load(std::memory_order_acquire))
            return false; // Queue full; never block RT or I/O thread

        buffer_[w] = evt;
        writeIndex_.store(nextW, std::memory_order_release);
        return true;
    }

    bool pop(ControlEvent& out) noexcept
    {
        const size_t r = readIndex_.load(std::memory_order_relaxed);
        if (r == writeIndex_.load(std::memory_order_acquire))
            return false;

        out = buffer_[r];
        readIndex_.store((r + 1) & kMask, std::memory_order_release);
        return true;
    }

    void clear() noexcept
    {
        readIndex_.store(writeIndex_.load(std::memory_order_acquire), std::memory_order_release);
    }

    [[nodiscard]] size_t approxSize() const noexcept
    {
        const size_t w = writeIndex_.load(std::memory_order_acquire);
        const size_t r = readIndex_.load(std::memory_order_acquire);
        return (w - r) & kMask;
    }

private:
    static constexpr size_t kMask = Capacity - 1;
    std::array<ControlEvent, Capacity> buffer_ {};
    alignas(64) std::atomic<size_t> writeIndex_ { 0 };
    alignas(64) std::atomic<size_t> readIndex_ { 0 };
};

} // namespace miniscratch
