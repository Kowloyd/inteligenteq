#pragma once
#include "../../DSP/Common/Types.h"
#include <atomic>

namespace rh
{
/** Optional exchange of detected resonances between plugin instances of one process.
    Every field is a relaxed atomic, nobody ever waits. Hosts that sandbox each plugin in its own
    process give every instance its own hub, in which case there is simply nothing to share. */
class InstanceHub
{
public:
    static constexpr int kSlots = 32, kPerSlot = 8;

    static InstanceHub& get ()
    {
        static InstanceHub h;
        return h;
    }

    int acquire () noexcept
    {
        for (int i = 0; i < kSlots; ++i)
        {
            bool f = false;
            if (slots[(size_t)i].used.compare_exchange_strong (f, true))
                return i;
        }
        return -1;
    }

    void release (int s) noexcept
    {
        if (s >= 0)
        {
            clear (s);
            slots[(size_t)s].used = false;
        }
    }

    void clear (int s) noexcept
    {
        if (s >= 0)
            for (auto& f : slots[(size_t)s].freq)
                f.store (0, std::memory_order_relaxed);
    }

    void publish (int s, int i, float hz) noexcept
    {
        if (s >= 0)
            slots[(size_t)s].freq[(size_t)i].store (hz, std::memory_order_relaxed);
    }

    /** Number of other instances currently treating a resonance within 30 cents of hz. */
    int countOthers (int self, double hz) const noexcept
    {
        int n = 0;
        for (int s = 0; s < kSlots; ++s)
        {
            if (s == self || ! slots[(size_t)s].used.load (std::memory_order_relaxed))
                continue;
            for (auto& f : slots[(size_t)s].freq)
                if (const float v = f.load (std::memory_order_relaxed); v > 0 && std::abs (centsBetween (v, hz)) < 30)
                {
                    ++n;
                    break;
                }
        }
        return n;
    }

private:
    struct Slot
    {
        std::atomic<bool> used{ false };
        std::array<std::atomic<float>, kPerSlot> freq{};
    };

    std::array<Slot, kSlots> slots;
};
}
