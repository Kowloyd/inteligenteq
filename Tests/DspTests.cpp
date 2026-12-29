#include "TestKit.h"
using namespace rh;
using namespace tk;

TEST ("00 FFT matches a direct DFT")
{
    RealFFT f;
    f.prepare (64);
    Rng r;
    std::vector<double> x (64), re (33), im (33);
    for (auto& v : x)
        v = r.bi();
    f.forward (x.data(), re.data(), im.data());
    for (int k = 0; k <= 32; ++k)
    {
        double a = 0, b = 0;
        for (int n = 0; n < 64; ++n)
        {
            a += x[(size_t)n] * std::cos (2 * kPi * k * n / 64);
            b -= x[(size_t)n] * std::sin (2 * kPi * k * n / 64);
        }
        NEAR (re[(size_t)k], a, 1e-10);
        NEAR (im[(size_t)k], b, 1e-10);
    }
}

TEST ("01 static resonance detection")
{
    for (double f : { 63.0, 187.0, 412.0, 1130.0, 2870.0, 6400.0 })
        for (auto q : { Quality::LowLatency, Quality::HighPrecision })
        {
            auto x = pink (48000, 4, -30);
            addSine (x, 48000, f, -20);
            Rig rig;
            rig.p.quality = q;
            rig.run (x);
            const auto* r = rig.near (f, 20);
            CHECK (r != nullptr);
            if (! r)
            {
                std::printf ("    missed %.0f Hz quality %d\n", f, (int)q);
                continue;
            }
            CHECK (r->cls == ResonanceClass::Static);
            CHECK (r->confidence > 0.6f);
            CHECK (r->slot >= 0);
            if (r->cls != ResonanceClass::Static || r->confidence < 0.6f)
                std::printf ("    %.0f Hz q%d cls %d conf %.2f\n", f, (int)q, (int)r->cls, r->confidence);
            CHECK (toneDb (rig.outL, 48000, f, 3, 4) < -23);
        }
}

TEST ("01b resonant filter excited by noise (finite Q)")
{
    auto x = pink (48000, 8, -30, 5);
    Svf s;
    const double g = BellCoefs::warp (520, 48000), k = 1.0 / 25;
    for (auto& v : x)
        v += 6.0 * s.band (v, g, k) * k;
    Rig rig;
    rig.run (x);
    const auto* r = rig.near (520, 60);
    CHECK (r != nullptr);
    if (r)
    {
        std::printf ("    f %.1f Q %.1f conf %.2f\n", r->freq, r->q, r->confidence);
        CHECK (r->confidence > 0.5f);
        CHECK (r->q > 8 && r->q < 70);
    }
}

TEST ("02 dynamic resonance detection")
{
    auto x = pink (48000, 8, -34);
    for (int i = 0; i < 8; ++i)
        addSine (x, 48000, 740, -18, i * 1.0 + 0.1, i * 1.0 + 0.65);
    Rig rig;
    int dyn = 0, seen = 0;
    rig.onBlock = [&] (Rig& r, double t)
    {
        if (t < 4)
            return;
        if (auto* i = r.near (740))
        {
            ++seen;
            dyn += i->cls == ResonanceClass::Dynamic;
        }
    };
    rig.run (x);
    CHECK (seen > 100);
    CHECK (dyn > seen * 8 / 10);
}

TEST ("03 moving resonance tracking")
{
    for (auto q : { Quality::LowLatency, Quality::HighPrecision })
    {
        auto f = [] (double t)
        {
            return 1200.0 * std::pow (2.0, 0.6 * std::sin (2 * kPi * 0.2 * t));
        };
        auto x = pink (48000, 10, -34);
        addSweep (x, 48000, f, -20);
        Rig rig;
        rig.p.quality = q;
        int n = 0, hit = 0, moving = 0;
        double err = 0;
        rig.onBlock = [&] (Rig& r, double t)
        {
            if (t < 1.5)
                return;
            ++n;
            if (auto* i = r.near (f (t), 80))
            {
                ++hit;
                err += std::abs (centsBetween (i->freq, f (t)));
                moving += i->cls == ResonanceClass::Moving;
            }
        };
        rig.run (x);
        std::printf ("    quality %d: found %.1f%%, mean error %.1f cents, classified moving %.1f%%\n", (int)q, 100.0 * hit / n,
                     err / std::max (1, hit), 100.0 * moving / n);
        CHECK (hit > n * 9 / 10);
        CHECK (err / hit < 25);
        CHECK (moving > n * 7 / 10);
    }
}

TEST ("04 transient peak rejection")
{
    auto x = pink (48000, 8, -40);
    for (int i = 0; i < 12; ++i)
    {
        const double t0 = 0.4 + i * 0.6, f = 300 * std::pow (1.27, i);
        for (size_t n = (size_t)(t0 * 48000); n < x.size(); ++n)
        {
            const double t = (double)n / 48000 - t0;
            if (t > 0.3)
                break;
            x[n] += 0.4 * std::exp (-t / 0.02) * std::sin (2 * kPi * f * t);
        }
    }
    Rig rig;
    int assigned = 0;
    rig.onBlock = [&] (Rig& r, double)
    {
        assigned += r.slotsActive();
    };
    rig.run (x);
    CHECK (assigned == 0);
}

TEST ("05 fundamental protection")
{
    auto x = pink (48000, 5, -60);
    addNote (x, 48000, 196, -14, 0, 5, 9);
    Rig on;
    on.p.fundamentalProtection = 1;
    on.p.harmonicProtection = 1;
    on.run (x);
    NEAR (toneDb (on.outL, 48000, 196, 3, 5), toneDb (x, 48000, 196, 3, 5), 0.3);
    CHECK (on.snap().pitches.count >= 1);
    if (on.snap().pitches.count)
        CHECK (std::abs (centsBetween (on.snap().pitches.p[0].hz, 196)) < 10);
    Rig man;
    man.p.fundamentalProtection = 1;
    auto& f = man.p.filters[0];
    f.on = true;
    f.freq = 196;
    f.q = 8;
    f.reduction = 9;
    man.run (x); // protection never blocks the user
    NEAR (toneDb (man.outL, 48000, 196, 3, 5) - toneDb (x, 48000, 196, 3, 5), -9, 0.2);
}

TEST ("06 harmonic protection, mono and polyphonic")
{
    const double chord[]{ 130.81, 164.81, 196.0 };
    for (int voices : { 1, 3 })
    {
        auto x = pink (48000, 6, -62);
        for (int v = 0; v < voices; ++v)
            addNote (x, 48000, chord[v], -20, 0, 6, 6, 14, (uint64_t)v + 3);
        Rig rig;
        rig.p.harmonicProtection = 1;
        rig.p.fundamentalProtection = 1;
        rig.run (x);
        double worst = 0;
        for (int v = 0; v < voices; ++v)
            for (int h = 1; h <= 10; ++h)
                worst = std::min (worst, toneDb (rig.outL, 48000, chord[v] * h, 4, 6) - toneDb (x, 48000, chord[v] * h, 4, 6));
        std::printf ("    %d voice(s): pitches %d, deepest cut on a partial %.2f dB\n", voices, rig.snap().pitches.count, worst);
        CHECK (worst > -1.0);
    }
    // the same chord with an inharmonic resonance: that one must still be found
    auto x = pink (48000, 6, -62);
    for (int v = 0; v < 3; ++v)
        addNote (x, 48000, chord[v], -20, 0, 6, 6, 14, (uint64_t)v + 3);
    addSine (x, 48000, 1433, -22);
    Rig rig;
    rig.run (x);
    CHECK (toneDb (rig.outL, 48000, 1433, 4, 6) < -25);
}

TEST ("07 mono processing")
{
    auto x = pink (48000, 3, -30);
    addSine (x, 48000, 900, -18);
    Rig r (48000, 1);
    r.run (x);
    CHECK (toneDb (r.outL, 48000, 900, 2, 3) < -21);
    CHECK (r.outR == x);
}

TEST ("08 stereo: linked, dual mono, adaptive")
{
    auto l = pink (48000, 5, -30, 1), r = pink (48000, 5, -30, 2);
    addSine (l, 48000, 900, -18);
    Buf quiet = r;
    addSine (r, 48000, 900, -40);
    Rig d (48000, 2);
    d.p.stereoMode = StereoMode::DualMono;
    d.p.link = 0;
    d.p.correlationProtection = false;
    addSine (quiet, 48000, 2500, -20);
    d.run (l, &quiet);
    CHECK (toneDb (d.outL, 48000, 900, 4, 5) < -21);
    CHECK (toneDb (d.outR, 48000, 2500, 4, 5) < -23);
    NEAR (toneDb (d.outR, 48000, 900, 4, 5), toneDb (quiet, 48000, 900, 4, 5), 0.5);
    Rig k (48000, 2);
    k.run (l, &r);
    const double dl = toneDb (k.outL, 48000, 900, 4, 5) - toneDb (l, 48000, 900, 4, 5),
                 dr = toneDb (k.outR, 48000, 900, 4, 5) - toneDb (r, 48000, 900, 4, 5);
    CHECK (dl < -3);
    NEAR (dl, dr, 0.5); // linked: the image does not shift
    Rig a (48000, 2);
    a.p.stereoMode = StereoMode::Adaptive;
    a.run (l, &l);
    double e = 0;
    for (size_t i = 0; i < l.size(); ++i)
        e = std::max (e, std::abs (a.outL[i] - a.outR[i]));
    CHECK (e < 1e-9);
}

TEST ("09 mid/side processing")
{
    const auto n = (size_t)(48000 * 5);
    auto m = pink (48000, 5, -30, 1), s = pink (48000, 5, -42, 2);
    addSine (s, 48000, 1700, -24);
    Buf l (n), r (n);
    for (size_t i = 0; i < n; ++i)
    {
        l[i] = m[i] + s[i];
        r[i] = m[i] - s[i];
    }
    Rig g (48000, 2);
    g.p.stereoMode = StereoMode::MidSide;
    g.p.link = 0;
    g.run (l, &r);
    Buf mo (n), so (n);
    for (size_t i = 0; i < n; ++i)
    {
        mo[i] = 0.5 * (g.outL[i] + g.outR[i]);
        so[i] = 0.5 * (g.outL[i] - g.outR[i]);
    }
    CHECK (toneDb (so, 48000, 1700, 4, 5) < -27);
    NEAR (toneDb (mo, 48000, 1000, 0, 5), toneDb (m, 48000, 1000, 0, 5), 0.2);
    Rig t (48000, 2);
    t.p.mode = OperatingMode::Manual;
    t.p.dcBlock = false;
    t.p.stereoMode = StereoMode::MidSide;
    t.run (l, &r);
    double e = 0;
    for (size_t i = 0; i < n; ++i)
        e = std::max (e, std::abs (t.outL[i] - l[i]));
    CHECK (e < 1e-14);
}

TEST ("10 filter stability and attenuation accuracy")
{
    for (double sr : { 44100.0, 192000.0 })
        for (double f : { 20.0, 1000.0, 20000.0 })
            for (double q : { 1.0, 100.0 })
                for (double red : { 6.0, 18.0 })
                {
                    NEAR (BellCoefs::make (BellCoefs::warp (f, sr), q, red).magnitudeDb (f, sr), -red, 1e-9);
                    if (f < 100 && q > 10)
                        continue; // settles too slowly to measure in a short signal
                    Buf x ((size_t)(sr * 1.5));
                    addSine (x, sr, f, -12);
                    Rig r (sr);
                    r.p.mode = OperatingMode::Manual;
                    r.p.dcBlock = false;
                    r.p.filters[31] = { .on = true, .freq = f, .q = q, .reduction = red };
                    r.run (x);
                    NEAR (toneDb (r.outL, sr, f, 0.7, 1.5) - toneDb (x, sr, f, 0.7, 1.5), -red, 0.05);
                }
    Rig r;
    r.p.mode = OperatingMode::Manual;
    Rng g;
    auto x = pink (48000, 20, -12); // violent modulation of all 32 filters
    r.onBlock = [&] (Rig& k, double)
    {
        for (auto& f : k.p.filters)
        {
            f.on = g.uni() > 0.1;
            f.freq = 20 * std::pow (1000.0, g.uni());
            f.q = std::pow (100.0, g.uni());
            f.reduction = 18 * g.uni();
            f.mode = (FilterMode)(int)(g.uni() * 2.99);
        }
    };
    r.run (x);
    double pk = 0;
    bool ok = true;
    for (double v : r.outL)
    {
        ok = ok && std::isfinite (v);
        pk = std::max (pk, std::abs (v));
    }
    CHECK (ok);
    CHECK (pk < 4);
    Rig z;
    Buf bad (48000, 0.1);
    bad[100] = NAN;
    bad[200] = INFINITY;
    z.run (bad);
    ok = true;
    for (double v : z.outL)
        ok = ok && std::isfinite (v);
    CHECK (ok);
}

TEST ("11 parameter smoothing: no clicks")
{
    // Energy above 9 kHz for a 300 Hz sine reveals discontinuities.
    auto hf = [] (const Buf& b)
    {
        double z1 = 0, z2 = 0, z3 = 0, m = 0;
        for (size_t i = 0; i < b.size(); ++i)
        {
            const double a = b[i] - z1;
            z1 = b[i];
            const double c = a - z2;
            z2 = a;
            const double d = c - z3;
            z3 = c;
            if (i > 4800)
                m = std::max (m, std::abs (d));
        }
        return m;
    };
    Buf x (48000 * 4);
    addSine (x, 48000, 300, -6, -1, 99);

    struct Case
    {
        const char* n;
        std::function<void (EngineParams&, bool)> f;
    };

    const Case cases[]{ { "frequency",
                          [] (auto& p, bool b)
                          {
                              p.filters[0].freq = b ? 290 : 1500;
                          } },
                        { "reduction",
                          [] (auto& p, bool b)
                          {
                              p.filters[0].reduction = b ? 18 : 0;
                          } },
                        { "q",
                          [] (auto& p, bool b)
                          {
                              p.filters[0].q = b ? 1 : 60;
                          } },
                        { "bypass filter",
                          [] (auto& p, bool b)
                          {
                              p.filters[0].bypass = b;
                          } },
                        { "input gain",
                          [] (auto& p, bool b)
                          {
                              p.inputGainDb = b ? 0 : -12;
                          } },
                        { "global bypass",
                          [] (auto& p, bool b)
                          {
                              p.bypass = b;
                          } },
                        { "monitor",
                          [] (auto& p, bool b)
                          {
                              p.monitor = b ? MonitorMode::Removed : MonitorMode::Processed;
                          } },
                        { "mode",
                          [] (auto& p, bool b)
                          {
                              p.filters[0].mode = b ? FilterMode::Static : FilterMode::Dynamic;
                          } },
                        { "stereo mode", [] (auto& p, bool b)
                          {
                              p.stereoMode = b ? StereoMode::MidSide : StereoMode::Linked;
                          } } };
    for (auto& c : cases)
    {
        Rig r (48000, 2);
        r.p.mode = OperatingMode::Manual;
        r.p.filters[0] = { .on = true, .freq = 320, .q = 3, .reduction = 12, .threshold = -40 };
        int k = 0;
        r.onBlock = [&] (Rig& g, double)
        {
            if (++k % 60 == 0)
                c.f (g.p, (k / 60) & 1);
        };
        r.run (x, &x);
        const double v = hf (r.outL);
        CHECK (v < 0.004);
        if (v >= 0.004)
            std::printf ("    %s: %.5f\n", c.n, v);
    }
}

TEST ("12 delta monitoring accuracy")
{
    auto x = pink (48000, 4, -24);
    addSine (x, 48000, 800, -14);
    Rig a, b;
    for (auto* r : { &a, &b })
    {
        r->p.dcBlock = false;
        r->p.filters[3] = { .on = true, .freq = 2000, .q = 2, .reduction = 10 };
    }
    b.p.monitor = MonitorMode::Removed;
    a.run (x);
    b.run (x);
    double e = 0, pk = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        e = std::max (e, std::abs (x[i] - a.outL[i] - b.outL[i]));
        pk = std::max (pk, std::abs (b.outL[i]));
    }
    std::printf ("    max |in - out - removed| = %.2e (removed peak %.3f)\n", e, pk);
    CHECK (e < 1e-12);
    CHECK (pk > 0.01);
    Rig c;
    c.p.filters = b.p.filters;
    c.p.dcBlock = false;
    c.p.monitor = MonitorMode::Difference;
    c.run (x);
    CHECK (c.outL == b.outL);
}

TEST ("13 sample-rate switching")
{
    Rig r;
    for (double sr : { 44100.0, 192000.0, 48000.0, 88200.0, 176400.0, 96000.0 })
    {
        auto x = pink (sr, 3, -30);
        addSine (x, sr, 1234, -18);
        r.sr = sr;
        r.prepare();
        r.run (x);
        const auto* i = r.near (1234, 15);
        CHECK (i != nullptr);
        CHECK (toneDb (r.outL, sr, 1234, 2, 3) < -21);
        if (! i)
            std::printf ("    missed at %.0f\n", sr);
    }
}

TEST ("14 block-size independence and bypass transparency")
{
    auto x = pink (48000, 2, -24);
    addSine (x, 48000, 800, -14);
    Buf ref;
    for (int b : { 1, 17, 64, 512, 4096 })
    {
        Rig r (48000, 1, b);
        r.p.mode = OperatingMode::Manual;
        r.p.filters[0] = { .on = true, .freq = 800, .reduction = 12, .threshold = -40, .mode = FilterMode::Dynamic };
        r.run (x);
        if (ref.empty())
            ref = r.outL;
        double e = 0;
        for (size_t i = 0; i < x.size(); ++i)
            e = std::max (e, std::abs (ref[i] - r.outL[i]));
        CHECK (e < 1e-9);
    }
    Rig y;
    y.p.bypass = true;
    y.run (x);
    CHECK (y.outL == x);
}

TEST ("15 all 32 filters are independent")
{
    auto x = Buf (48000 * 2);
    std::array<double, 32> f;
    for (int i = 0; i < 32; ++i)
    {
        f[(size_t)i] = 40 * std::pow (2.0, i * 0.28);
        addSine (x, 48000, f[(size_t)i], -36);
    }
    Rig r;
    r.p.mode = OperatingMode::Manual;
    r.p.dcBlock = false;
    for (size_t i = 0; i < 32; ++i)
        r.p.filters[i] = { .on = true, .freq = f[i], .q = 30, .reduction = 1 + 0.5 * (double)i };
    r.run (x);
    for (size_t i = 0; i < 32; ++i)
    {
        double want = 0;
        for (size_t j = 0; j < 32; ++j)
            want += BellCoefs::make (BellCoefs::warp (f[j], 48000), 30, 1 + 0.5 * (double)j).magnitudeDb (f[i], 48000);
        if (f[i] > 80)
            NEAR (toneDb (r.outL, 48000, f[i], 1, 2) - toneDb (x, 48000, f[i], 1, 2), want, 0.15);
    }
}

TEST ("16 dynamic filter threshold, attack and release")
{
    Buf x (48000 * 3);
    addSine (x, 48000, 1000, -20, 0, 1);
    addSine (x, 48000, 1000, -40, 1, 3);
    Rig r;
    r.p.mode = OperatingMode::Manual;
    r.p.filters[0] = {
        .on = true, .freq = 1000, .q = 4, .reduction = 12, .attackMs = 20, .releaseMs = 200, .threshold = -28, .mode = FilterMode::Dynamic
    };
    double atk = 0, rel = 0;
    r.block = 16;
    r.prepare();
    r.onBlock = [&] (Rig& g, double t)
    {
        const double d = g.e->filters.meters[0].red;
        if (atk == 0 && d > 8 * 0.632)
            atk = t;
        if (t > 1.01 && rel == 0 && d < 8 * 0.368)
            rel = t - 1;
    };
    r.run (x);
    NEAR (toneDb (r.outL, 48000, 1000, 0.5, 0.95), -28, 0.2);
    NEAR (toneDb (r.outL, 48000, 1000, 2.3, 2.95), -40, 0.1);
    NEAR (atk, 0.020, 0.008);
    NEAR (rel, 0.2, 0.03);
}

TEST ("17 user tracking filter follows a moving peak, lock holds it")
{
    auto f = [] (double t)
    {
        return 1000.0 * std::pow (2.0, 0.25 * std::sin (2 * kPi * 0.25 * t));
    };
    auto x = pink (48000, 8, -40);
    addSweep (x, 48000, f, -20);
    for (bool lock : { false, true })
    {
        Rig r;
        r.p.mode = OperatingMode::Manual;
        r.p.filters[0] = {
            .on = true, .locked = lock, .freq = 1000, .q = 6, .reduction = 12, .threshold = -45, .mode = FilterMode::Tracking
        };
        double e = 0;
        int n = 0;
        r.onBlock = [&] (Rig& g, double t)
        {
            if (t > 2)
            {
                e += std::abs (centsBetween (g.e->filters.meters[0].freq, lock ? 1000.0 : f (t)));
                ++n;
            }
        };
        r.run (x);
        std::printf ("    %s: mean filter error %.1f cents\n", lock ? "locked" : "tracking", e / n);
        CHECK (e / n < (lock ? 0.5 : 25));
    }
}

TEST ("18 transparency limits cumulative attenuation")
{
    auto x = pink (48000, 5, -50);
    for (int i = 0; i < 14; ++i)
        addSine (x, 48000, 200 * std::pow (1.37, i), -28);
    for (double t : { 0.0, 1.0 })
    {
        Rig r;
        r.p.transparency = t;
        r.p.maxResonances = 32;
        r.p.budgetDb = 30;
        r.p.sensitivity = 1;
        double worst = 0;
        r.onBlock = [&] (Rig& g, double)
        {
            worst = std::max (worst, (double)g.e->filters.totalReduction);
        };
        r.run (x);
        std::printf ("    transparency %.0f%%: total %.1f dB\n", t * 100, worst);
        CHECK (worst <= 30 * (1.2 - 0.7 * t) + 0.5);
    }
}

TEST ("19 memory: learn, approve, ignore, persistence")
{
    auto x = pink (48000, 7, -30);
    addSine (x, 48000, 630, -18);
    Rig r;
    r.e->analysis.memory.startLearning (5);
    r.run (x);
    auto& mem = r.e->analysis.memory;
    CHECK (! mem.isLearning());
    auto v = mem.copy();
    CHECK (v.size() >= 1 && v.size() <= 3);
    if (v.empty())
        return;
    NEAR (v[0].freq, 630, 3);
    CHECK (mem.toCsv().find ("STATIC") != std::string::npos);
    mem.setApproval (v[0].id, Approval::Ignored);
    Rig r2;
    r2.e->analysis.memory.replaceAll (mem.copy());
    r2.run (x);
    NEAR (toneDb (r2.outL, 48000, 630, 5, 7), toneDb (x, 48000, 630, 5, 7), 0.1);
}

TEST ("20 hybrid proposes but does not touch audio; user slots survive automatic mode")
{
    auto x = pink (48000, 4, -30);
    addSine (x, 48000, 900, -18);
    Rig h;
    h.p.dcBlock = false;
    h.p.mode = OperatingMode::Hybrid;
    h.run (x);
    CHECK (h.outL == x);
    CHECK (h.near (900) != nullptr);
    Rig a;
    for (int i = 0; i < 5; ++i)
        a.p.filters[(size_t)i] = { .on = true, .locked = true, .freq = 5000.0 + i * 700, .q = 5, .reduction = 3 };
    a.run (x);
    CHECK (a.slotsActive() >= 1);
    for (size_t i = 0; i < 5; ++i)
    {
        CHECK (a.e->filters.meters[i].owner == 2);
        NEAR (a.e->filters.meters[i].freq.load(), 5000.0 + (double)i * 700, 1);
    }
}

TEST ("21 loudness compensation restores level")
{
    auto x = pink (48000, 8, -20);
    Rig r;
    r.p.mode = OperatingMode::Manual;
    r.p.dcBlock = false;
    r.p.loudnessComp = true;
    r.p.filters[0] = { .on = true, .freq = 100, .q = 1, .reduction = 6 };
    r.run (x);
    NEAR (rmsDb (r.outL, 48000, 5, 8), rmsDb (x, 48000, 5, 8), 0.3);
}

TEST ("22 instances exchange resonances")
{
    auto x = pink (48000, 3, -30);
    addSine (x, 48000, 900, -18);
    Rig a, b;
    a.p.multiInstance = b.p.multiInstance = true;
    a.run (x);
    b.run (x);
    const auto* i = b.near (900);
    CHECK (i && i->shared == 1);
}

int main (int argc, char** argv)
{
    return runAll (argc, argv);
}
