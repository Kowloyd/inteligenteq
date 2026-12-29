#pragma once
// Minimal test registry plus deterministic synthetic signals.
#include "DSP/Engine/Engine.h"
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace tk
{
struct Test
{
    const char* name;
    std::function<void()> fn;
};

inline std::vector<Test>& tests ()
{
    static std::vector<Test> t;
    return t;
}

inline int& failures ()
{
    static int f = 0;
    return f;
}

struct Reg
{
    Reg (const char* n, std::function<void()> f) { tests().push_back ({ n, std::move (f) }); }
};

#define TK_CAT2(a, b) a##b
#define TK_CAT(a, b) TK_CAT2 (a, b)
#define TEST(name)                                                                                                                         \
    static void TK_CAT (tf_, __LINE__)();                                                                                                  \
    static tk::Reg TK_CAT (tr_, __LINE__) (name, TK_CAT (tf_, __LINE__));                                                                  \
    static void TK_CAT (tf_, __LINE__)()
#define CHECK(c)                                                                                                                           \
    do                                                                                                                                     \
    {                                                                                                                                      \
        if (! (c))                                                                                                                         \
        {                                                                                                                                  \
            ++tk::failures();                                                                                                              \
            std::printf ("    FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);                                                                  \
        }                                                                                                                                  \
    } while (0)
#define NEAR(a, b, tol)                                                                                                                    \
    do                                                                                                                                     \
    {                                                                                                                                      \
        const double a_ = (a), b_ = (b);                                                                                                   \
        if (! (std::abs (a_ - b_) <= (tol)))                                                                                               \
        {                                                                                                                                  \
            ++tk::failures();                                                                                                              \
            std::printf ("    FAIL %s:%d  %s = %.6g, expected %.6g +- %.3g\n", __FILE__, __LINE__, #a, a_, b_, (double)(tol));             \
        }                                                                                                                                  \
    } while (0)

struct Rng
{
    uint64_t s = 0x9E3779B97F4A7C15ull;

    double uni ()
    {
        s ^= s << 13;
        s ^= s >> 7;
        s ^= s << 17;
        return (double)(s >> 11) / 9007199254740992.0;
    }

    double bi () { return 2 * uni() - 1; }
};

struct Pink
{
    Rng r;
    double b[7]{};

    double next ()
    { // Kellet filter
        const double w = r.bi();
        b[0] = .99886 * b[0] + w * .0555179;
        b[1] = .99332 * b[1] + w * .0750759;
        b[2] = .969 * b[2] + w * .153852;
        b[3] = .8665 * b[3] + w * .3104856;
        b[4] = .55 * b[4] + w * .5329522;
        b[5] = -.7616 * b[5] - w * .016898;
        const double o = b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * .5362;
        b[6] = w * .115926;
        return o * 0.11;
    }
};

using Buf = std::vector<double>;

inline Buf pink (double sr, double sec, double gainDb, uint64_t seed = 1)
{
    Pink p;
    p.r.s ^= seed * 0x2545F4914F6CDD1Dull;
    Buf b ((size_t)(sr * sec));
    const double g = rh::dbToGain (gainDb);
    for (auto& v : b)
        v = p.next() * g;
    return b;
}

inline void addSine (Buf& b, double sr, double f, double db, double t0 = 0, double t1 = 1e9)
{
    const double g = rh::dbToGain (db);
    for (size_t i = 0; i < b.size(); ++i)
    {
        const double t = (double)i / sr;
        if (t < t0 || t > t1)
            continue;
        const double e = std::min ({ 1.0, (t - t0) / 0.005, (t1 - t) / 0.005 });
        b[i] += e * g * std::sin (2 * rh::kPi * f * t);
    }
}

/** Instantaneous-frequency oscillator. */
inline void addSweep (Buf& b, double sr, const std::function<double (double)>& f, double db)
{
    double ph = 0;
    const double g = rh::dbToGain (db);
    for (size_t i = 0; i < b.size(); ++i)
    {
        ph += 2 * rh::kPi * f ((double)i / sr) / sr;
        b[i] += g * std::sin (ph);
    }
}

/** Harmonic note; roll-off in dB/octave, small deterministic level irregularity. */
inline void addNote (Buf& b, double sr, double f0, double db, double t0, double t1, double roll = 6, int maxH = 20, uint64_t seed = 7)
{
    Rng r;
    r.s ^= seed * 977;
    for (int h = 1; h <= maxH && f0 * h < std::min (15000.0, sr * 0.45); ++h)
        addSine (b, sr, f0 * h, db - roll * std::log2 ((double)h) + 2.5 * r.bi(), t0, t1);
}

/** Runs a mono or stereo signal through a synchronous engine. */
struct Rig
{
    std::unique_ptr<rh::Engine> e = std::make_unique<rh::Engine>();
    rh::EngineParams p;
    double sr;
    int block, ch;
    Buf outL, outR;
    std::function<void (Rig&, double)> onBlock; // time in seconds

    Rig (double s = 48000, int channels = 1, int b = 256) : sr (s), block (b), ch (channels) { prepare(); }

    void prepare ()
    {
        e->prepare (sr, block, ch, [this] (rh::EngineParams& d) { d = p; }, true);
    }

    void run (const Buf& l, const Buf* r = nullptr)
    {
        outL = l;
        if (r)
            outR = *r;
        else
            outR = l;
        for (size_t i = 0; i < l.size(); i += (size_t)block)
        {
            const int n = (int)std::min ((size_t)block, l.size() - i);
            double* c[2]{ outL.data() + i, outR.data() + i };
            e->process (c, ch, n, p);
            e->analysis.snapshots.update();
            if (onBlock)
                onBlock (*this, (double)(i + (size_t)n) / sr);
        }
    }

    const rh::AnalysisSnapshot& snap () const { return e->analysis.snapshots.read(); }

    const rh::ResonanceInfo* near (double hz, double cents = 40) const
    {
        const rh::ResonanceInfo* b = nullptr;
        for (int i = 0; i < snap().count; ++i)
        {
            auto& r = snap().resonances[(size_t)i];
            if (std::abs (rh::centsBetween (r.freq, hz)) < cents && (! b || r.confidence > b->confidence))
                b = &r;
        }
        return b;
    }

    int slotsActive () const
    {
        int n = 0;
        for (auto& m : e->filters.meters)
            n += m.owner.load() == 1;
        return n;
    }
};

/** Amplitude (dB) of frequency f over [t0,t1), Hann-weighted projection. */
inline double toneDb (const Buf& b, double sr, double f, double t0, double t1)
{
    double re = 0, im = 0, w = 0;
    const auto a = (size_t)(t0 * sr), z = std::min (b.size(), (size_t)(t1 * sr));
    for (size_t i = a; i < z; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (2 * rh::kPi * (double)(i - a) / (double)(z - a)), ph = 2 * rh::kPi * f * (double)i / sr;
        re += b[i] * h * std::cos (ph);
        im += b[i] * h * std::sin (ph);
        w += h;
    }
    return rh::gainToDb (2 * std::sqrt (re * re + im * im) / w);
}

inline double rmsDb (const Buf& b, double sr, double t0, double t1)
{
    double s = 0;
    const auto a = (size_t)(t0 * sr), z = std::min (b.size(), (size_t)(t1 * sr));
    for (size_t i = a; i < z; ++i)
        s += b[i] * b[i];
    return rh::powToDb (s / (double)(z - a));
}

inline int runAll (int argc, char** argv)
{
    int ran = 0;
    for (auto& t : tests())
    {
        if (argc > 1 && std::string (t.name).find (argv[1]) == std::string::npos)
            continue;
        const int before = failures();
        std::printf ("[ RUN  ] %s\n", t.name);
        std::fflush (stdout);
        t.fn();
        ++ran;
        std::printf ("[ %s ] %s\n", failures() == before ? " OK " : "FAIL", t.name);
        std::fflush (stdout);
    }
    std::printf ("\n%d tests, %d failed checks\n", ran, failures());
    return failures() ? 1 : 0;
}
}
