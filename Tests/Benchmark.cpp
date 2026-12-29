// Prints measured figures. Nothing here is a guarantee; rerun on the target machine.
#include "TestKit.h"
#include <chrono>
using namespace rh;
using namespace tk;

int main (int argc, char** argv)
{
    const double longSeconds = argc > 1 ? std::atof (argv[1]) : 120;
    std::puts ("== Detection statistics (synthetic, seeded; default settings, High Precision) ==");
    Rng g;
    int tp = 0, fn = 0;
    std::array<int, 3> hits{}, all{};
    double centsErr = 0, delay = 0;
    int delayN = 0;
    for (int i = 0; i < 60; ++i)
    {
        const double f = 50 * std::pow (200.0, g.uni()), snr = 12 + 14 * g.uni();
        auto x = pink (48000, 4, -30, (uint64_t)i + 1);
        Rig q;
        q.run (x);
        q.e->analysis.snapshots.update();
        const double grid = Spectrum::grid (q.snap().baseline.size() ? [&] { std::array<float, kGrid> b; for (int k = 0; k < kGrid; ++k) { const double pos = std::log (gridHz (k) / kMinFreq) / std::log (kMaxFreq / kMinFreq) * (kDisplayPoints - 1); b[(size_t) k] = q.snap().baseline[(size_t) std::clamp ((int) pos, 0, kDisplayPoints - 1)]; } return b; }() : std::array<float, kGrid> {}, f);
        addSine (x, 48000, f, grid + snr, 0.5);
        Rig r;
        double first = 0;
        r.onBlock = [&] (Rig& k, double t)
        {
            if (first == 0)
                if (auto* n = k.near (f, 30); n && n->slot >= 0)
                    first = t - 0.5;
        };
        r.run (x);
        if (auto* n = r.near (f, 30); ++all[(size_t)std::min (2.0, (snr - 12) / 4.67)], n && n->confidence >= 0.6f)
        {
            ++tp;
            ++hits[(size_t)std::min (2.0, (snr - 12) / 4.67)];
            centsErr += std::abs (centsBetween (n->freq, f));
        }
        else
            ++fn;
        if (first > 0)
        {
            delay += first;
            ++delayN;
        }
    }
    std::printf (
        "steady tone 12-26 dB above local spectrum: %d/%d detected (false negative rate %.1f%%), mean frequency error %.2f cents, mean time to engage %.0f ms\n",
        tp, tp + fn, 100.0 * fn / (tp + fn), centsErr / std::max (1, tp), 1000 * delay / std::max (1, delayN));

    std::printf ("  by prominence: 12-17 dB %d/%d, 17-21 dB %d/%d, 21-26 dB %d/%d\n", hits[0], all[0], hits[1], all[1], hits[2], all[2]);

    double fp = 0, sec = 0;
    for (int i = 0; i < 12; ++i)
    {
        auto x = pink (48000, 10, -20, (uint64_t)i + 100);
        Rig r;
        std::vector<uint32_t> ids;
        r.onBlock = [&] (Rig& k, double)
        {
            for (int n = 0; n < k.snap().count; ++n)
                if (auto& q = k.snap().resonances[(size_t)n]; q.slot >= 0 && std::find (ids.begin(), ids.end(), q.id) == ids.end())
                    ids.push_back (q.id);
        };
        r.run (x);
        fp += (double)ids.size();
        sec += 10;
    }
    std::printf ("pink noise, no resonance: %.2f false engagements per minute\n", fp / sec * 60);

    double fpm = 0, cut = 0;
    int partials = 0;
    for (int i = 0; i < 12; ++i)
    {
        auto x = pink (48000, 8, -58, (uint64_t)i + 200);
        std::vector<std::array<double, 3>> notes;
        for (int v = 0; v < 3; ++v)
            for (int n = 0; n < 8; ++n)
            {
                const double f = noteHz (40 + (int)(g.uni() * 32));
                addNote (x, 48000, f, -20 - 6 * g.uni(), n * 1.0 + 0.02 * v, n + 0.95, 4 + 5 * g.uni(), 16,
                         (uint64_t)(i * 100 + v * 10 + n));
                notes.push_back ({ f, n + 0.3, n + 0.9 });
            }
        Rig r;
        r.run (x);
        for (auto& n : notes)
            for (int h = 1; h <= 6; ++h)
            {
                const double d = toneDb (r.outL, 48000, n[0] * h, n[1], n[2]) - toneDb (x, 48000, n[0] * h, n[1], n[2]);
                ++partials;
                if (d < -1.5)
                    ++fpm;
                cut = std::min (cut, d);
            }
    }
    std::printf ("random 3-voice music, no resonance: %.1f%% of partials cut by more than 1.5 dB, deepest %.1f dB\n", 100 * fpm / partials,
                 cut);

    std::puts ("\n== Tracking error (0.6 octave sine sweep around 1.2 kHz) ==");
    for (double rate : { 0.1, 0.2, 0.4 })
        for (int q : { 0, 1 })
        {
            auto f = [rate] (double t)
            {
                return 1200 * std::exp2 (0.6 * std::sin (2 * kPi * rate * t));
            };
            auto x = pink (48000, 10, -34);
            addSweep (x, 48000, f, -20);
            Rig r;
            r.p.quality = (Quality)q;
            int n = 0, hit = 0;
            double e = 0;
            r.onBlock = [&] (Rig& k, double t)
            {
                if (t < 2)
                    return;
                ++n;
                if (auto* i = k.near (f (t), 100))
                {
                    ++hit;
                    e += std::abs (centsBetween (i->freq, f (t)));
                }
            };
            r.run (x);
            std::printf ("LFO %.1f Hz, %s: on target %.0f%%, mean error %.1f cents\n", rate, q ? "High Precision" : "Low Latency  ",
                         100.0 * hit / n, e / std::max (1, hit));
        }

    std::puts ("\n== CPU: share of one core, stereo, 32 dynamic filters active ==");
    using C = std::chrono::steady_clock;
    for (double sr : { 48000.0, 96000.0, 192000.0 })
    {
        const double s = 10;
        auto l = pink (sr, s, -20), r = pink (sr, s, -20, 2);
        Engine e;
        EngineParams p;
        for (int i = 0; i < 32; ++i)
            p.filters[(size_t)i] = {
                .on = true, .freq = 40 * std::pow (2.0, i * 0.28), .q = 8, .reduction = 9, .threshold = -60, .mode = FilterMode::Dynamic
            };
        double t[2];
        for (int sync : { 0, 1 })
        {
            e.prepare (sr, 512, 2, [] (EngineParams& d) { d.mode = OperatingMode::Manual; }, sync);
            if (! sync)
                e.stop();
            const auto a = C::now();
            double pk = 0;
            for (size_t i = 0; i + 512 <= l.size(); i += 512)
            {
                double* c[2]{ l.data() + i, r.data() + i };
                const auto b = C::now();
                e.process (c, 2, 512, p);
                pk = std::max (pk, std::chrono::duration<double> (C::now() - b).count());
            }
            t[sync] = std::chrono::duration<double> (C::now() - a).count() / s;
            (void)pk;
        }
        std::printf ("%.0f kHz: audio thread %.2f%%, analysis thread %.2f%%\n", sr / 1000, 100 * t[0], 100 * std::max (0.0, t[1] - t[0]));
    }

    std::printf ("\n== Long run: %.0f s of audio, automatic mode ==\n", longSeconds);
    {
        Rig r;
        auto x = pink (48000, 10, -24);
        addSine (x, 48000, 480, -12);
        double pk = 0;
        bool ok = true;
        const auto a = C::now();
        for (double t = 0; t < longSeconds; t += 10)
        {
            r.run (x);
            for (double v : r.outL)
            {
                ok = ok && std::isfinite (v);
                pk = std::max (pk, std::abs (v));
            }
        }
        std::printf ("finite output: %s, peak %.2f dBFS, 480 Hz reduced by %.2f dB at the end, %.0fx real time\n", ok ? "yes" : "NO",
                     gainToDb (pk), toneDb (x, 48000, 480, 5, 10) - toneDb (r.outL, 48000, 480, 5, 10),
                     longSeconds / std::chrono::duration<double> (C::now() - a).count());
    }
    std::printf ("\nReported plugin latency: %d samples\n", Engine::latencySamples());
}
