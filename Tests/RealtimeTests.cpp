// Verifies the audio-thread rules: no allocation, no deallocation, no waiting on the analysis thread.
#include "TestKit.h"
#include <chrono>
#include <cstdlib>
#include <new>
#include <thread>

static thread_local bool gForbid = false;
static thread_local int gHits = 0;

static void* countedAlloc (std::size_t n)
{
    if (gForbid)
        ++gHits;
    if (void* p = std::malloc (n ? n : 1))
        return p;
    throw std::bad_alloc();
}

void* operator new (std::size_t n)
{
    return countedAlloc (n);
}

void* operator new[] (std::size_t n)
{
    return countedAlloc (n);
}

void operator delete (void* p) noexcept
{
    if (gForbid)
        ++gHits;
    std::free (p);
}

void operator delete[] (void* p) noexcept
{
    if (gForbid)
        ++gHits;
    std::free (p);
}

void operator delete (void* p, std::size_t) noexcept
{
    if (gForbid)
        ++gHits;
    std::free (p);
}

void operator delete[] (void* p, std::size_t) noexcept
{
    if (gForbid)
        ++gHits;
    std::free (p);
}

using namespace rh;
using namespace tk;

TEST ("RT1 process() never allocates, in any mode")
{
    Engine e;
    EngineParams p;
    std::mutex m;
    Rng g;
    for (double sr : { 48000.0, 192000.0 })
    {
        e.prepare (
            sr, 512, 2,
            [&] (EngineParams& d)
            {
                std::lock_guard l (m);
                d = p;
            },
            false);
        auto l = pink (sr, 3, -20), r = pink (sr, 3, -20, 4);
        addSine (l, sr, 700, -10);
        addSine (r, sr, 3000, -10);
        for (size_t i = 0; i + 512 <= l.size(); i += 512)
        {
            if (i % 8192 == 0)
            {
                std::lock_guard k (m);
                p.stereoMode = (StereoMode)(int)(g.uni() * 3.99);
                p.mode = (OperatingMode)(int)(g.uni() * 2.99);
                p.monitor = (MonitorMode)(int)(g.uni() * 4.99);
                p.quality = (Quality)(int)(g.uni() * 1.99);
                for (auto& f : p.filters)
                {
                    f.on = g.uni() > 0.5;
                    f.freq = 20 * std::pow (1000.0, g.uni());
                    f.mode = (FilterMode)(int)(g.uni() * 2.99);
                }
            }
            double* c[2]{ l.data() + i, r.data() + i };
            const EngineParams local = p;
            gForbid = true;
            e.process (c, 2, 512, local);
            gForbid = false;
            std::this_thread::sleep_for (std::chrono::microseconds (300));
        }
    }
    CHECK (gHits == 0);
    std::printf ("    allocations/deallocations on the audio thread: %d\n", gHits);
}

TEST ("RT2 synchronous analysis is allocation free too")
{
    Rig r;
    auto x = pink (48000, 3, -30);
    addSine (x, 48000, 640, -15);
    int n = 0;
    double* c[1];
    r.p.multiInstance = true;
    r.e->analysis.memory.startLearning (30);
    for (size_t i = 0; i + 256 <= x.size(); i += 256)
    {
        c[0] = x.data() + i;
        gHits = 0;
        gForbid = true;
        r.e->process (c, 1, 256, r.p);
        gForbid = false;
        n += gHits;
    }
    CHECK (n == 0);
}

TEST ("RT3 a stalled analysis thread cannot block audio")
{
    Engine e;
    EngineParams p;
    std::atomic<bool> stall{ true };
    e.prepare (
        48000, 512, 2,
        [&] (EngineParams& d)
        {
            while (stall)
                std::this_thread::sleep_for (std::chrono::milliseconds (1));
            d = p;
        },
        false);
    auto x = pink (48000, 6, -20), y = x;
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i + 512 <= x.size(); i += 512)
    {
        double* c[2]{ x.data() + i, y.data() + i };
        e.process (c, 2, 512, p);
    }
    const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    CHECK (s < 3.0);
    CHECK (e.droppedFrames() > 0);
    stall = false;
    std::printf ("    6 s of audio processed in %.2f s with the analyser stalled\n", s);
}

TEST ("RT4 live analysis thread detects and engages filters")
{
    Engine e;
    EngineParams p;
    e.prepare (48000, 512, 1, [&] (EngineParams& d) { d = p; }, false);
    auto x = pink (48000, 4, -30);
    addSine (x, 48000, 900, -16);
    const auto dry = x;
    for (size_t i = 0; i + 512 <= x.size(); i += 512)
    {
        double* c[1]{ x.data() + i };
        e.process (c, 1, 512, p);
        std::this_thread::sleep_for (std::chrono::milliseconds (4));
    }
    CHECK (toneDb (x, 48000, 900, 3, 3.9) < toneDb (dry, 48000, 900, 3, 3.9) - 3);
}

int main (int argc, char** argv)
{
    return runAll (argc, argv);
}
