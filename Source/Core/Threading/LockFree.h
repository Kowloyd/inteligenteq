#pragma once
#include <array>
#include <atomic>
#include <cstring>
#include <vector>

namespace rh
{
/** Wait-free "latest value" exchange: one writer thread, one reader thread.
    The reader always sees a complete object; intermediate values may be skipped. */
template <typename T>
class TripleBuffer
{
public:
    T& writeSlot () noexcept { return slots[(size_t)back]; }

    void publish () noexcept { back = middle.exchange (back | kDirty, std::memory_order_acq_rel) & kIndex; }

    /** Returns true when a newer value became readable. */
    bool update () noexcept
    {
        if ((middle.load (std::memory_order_relaxed) & kDirty) == 0)
            return false;
        front = middle.exchange (front, std::memory_order_acq_rel) & kIndex;
        return true;
    }

    const T& read () const noexcept { return slots[(size_t)front]; }

private:
    static constexpr int kDirty = 4, kIndex = 3;
    std::array<T, 3> slots{};
    std::atomic<int> middle{ 1 };
    int back = 0, front = 2;
};

/** SPSC ring of interleaved float frames. The producer never waits: a frame that
    does not fit is dropped and counted. */
template <int Channels>
class FrameFifo
{
public:
    /** Not thread safe: call only while neither side is running. */
    void prepare (int minFrames)
    {
        size_t n = 1;
        while (n < (size_t)minFrames)
            n <<= 1;
        data.assign (n * Channels, 0.0f);
        mask = n - 1;
        reset();
    }

    void reset () noexcept
    {
        w.store (0);
        r.store (0);
        dropped.store (0);
    }

    /** fill(frame, float* out) is called for each of n frames. */
    template <typename Fn>
    bool push (int n, Fn&& fill) noexcept
    {
        const auto wp = w.load (std::memory_order_relaxed);
        if (mask + 1 - (wp - r.load (std::memory_order_acquire)) < (size_t)n)
        {
            dropped.fetch_add ((unsigned)n, std::memory_order_relaxed);
            return false;
        }
        for (int i = 0; i < n; ++i)
            fill (i, &data[((wp + (size_t)i) & mask) * Channels]);
        w.store (wp + (size_t)n, std::memory_order_release);
        return true;
    }

    size_t available () const noexcept { return w.load (std::memory_order_acquire) - r.load (std::memory_order_relaxed); }

    /** Copies n frames, de-interleaved, into out[channel]. Caller checks available(). */
    void pop (float* const* out, int n) noexcept
    {
        const auto rp = r.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            const float* f = &data[((rp + (size_t)i) & mask) * Channels];
            for (int c = 0; c < Channels; ++c)
                out[c][i] = f[c];
        }
        r.store (rp + (size_t)n, std::memory_order_release);
    }

    unsigned droppedFrames () const noexcept { return dropped.load (std::memory_order_relaxed); }

private:
    std::vector<float> data;
    size_t mask = 0;
    std::atomic<size_t> w{ 0 }, r{ 0 };
    std::atomic<unsigned> dropped{ 0 };
};
}
