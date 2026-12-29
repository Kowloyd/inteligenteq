#include "PeakExtractor.h"

namespace rh
{
void PeakExtractor::extract (const SpectrumSet& set, Quality quality, double lowHz, double highHz, PeakList& out) noexcept
{
    out.count = 0;
    const auto lim = regionLimits (quality);
    const double lo[]{ 0, lim[0], lim[1] }, hi[]{ lim[0], lim[1], 1e9 };
    static constexpr size_t res[]{ 2, 1, 0 };

    for (int region = 0; region < 3; ++region)
    {
        const auto& s = set[res[region]];
        const auto& d = s.db;
        const int bins = (int)d.size();
        const int k0 = std::max (3, (int)std::ceil (std::max (lo[region], lowHz) / s.binHz));
        const int k1 = std::min (bins - 4, (int)(std::min (hi[region], highHz) / s.binHz));
        for (int k = k0; k <= k1; ++k)
        {
            const auto i = (size_t)k;
            const float c = d[i];
            if (c < -100 || c <= d[i - 1] || c < d[i + 1] || c <= d[i - 2] || c < d[i + 2])
                continue;
            const double coarse = k * s.binHz;
            const float base = Spectrum::grid (s.baselineDb, coarse), prom = c - base;
            if (prom < 6)
                continue;

            Peak p;
            const double a = d[i - 1], g = d[i + 1], den = a - 2.0 * c + g;
            const double off = std::abs (den) > 1e-9 ? std::clamp (0.5 * (a - g) / den, -0.5, 0.5) : 0.0;
            p.freq = (k + off) * s.binHz;
            p.binHz = s.binHz;
            p.lag = s.lagSeconds;
            p.window = s.windowSeconds;
            p.db = (float)(c - 0.25 * (a - g) * off);
            p.prominence = p.db - base;
            p.snr = p.db - Spectrum::grid (s.noiseDb, coarse);

            // -3 dB width, with the width of the analysis window removed
            const float half = p.db - 3.0f;
            double l = k, r = k;
            for (int j = k; j > std::max (1, k - 200); --j)
                if (d[(size_t)j - 1] < half)
                {
                    const double y1 = d[(size_t)j], y0 = d[(size_t)j - 1];
                    l = j - (y1 - half) / std::max (1e-6, y1 - y0);
                    break;
                }
                else
                    l = j - 1;
            for (int j = k; j < std::min (bins - 2, k + 200); ++j)
                if (d[(size_t)j + 1] < half)
                {
                    const double y0 = d[(size_t)j], y1 = d[(size_t)j + 1];
                    r = j + (y0 - half) / std::max (1e-6, y0 - y1);
                    break;
                }
                else
                    r = j + 1;
            const double w = r - l, bw = std::sqrt (std::max (w * w - s.mainLobeBins * s.mainLobeBins, 0.0)) * s.binHz;
            p.q = (float)std::clamp (p.freq / std::max (bw, p.freq / 100.0), 0.5, 100.0);
            if (p.q < 1.5)
                continue;

            p.slowDb = powToDb (std::max ({ s.slow[i - 1], s.slow[i], s.slow[i + 1] }));

            // local contrast: drop to the deeper-than-average neighbourhood 1/6 octave away
            p.contrast = p.db - 0.5f * (s.levelNear (p.freq * 0.891, 1) + s.levelNear (p.freq * 1.122, 1));

            if (out.count < kMaxPeaks)
                out.p[(size_t)out.count++] = p;
            else
            {
                auto weakest = std::min_element (out.p.begin(), out.p.end(), [] (auto& x, auto& y) { return x.prominence < y.prominence; });
                if (weakest->prominence < p.prominence)
                    *weakest = p;
            }
        }
    }

    // Spectral context: how far does the peak rise above the *other* peaks within one octave?
    for (int i = 0; i < out.count; ++i)
    {
        auto& p = out.p[(size_t)i];
        std::array<float, kMaxPeaks> near, nearSlow;
        int n = 0;
        for (int j = 0; j < out.count; ++j)
        {
            const double ratio = out.p[(size_t)j].freq / p.freq;
            if (j != i && ratio > 0.5 && ratio < 2.0 && std::abs (ratio - 1) > 0.04)
            {
                near[(size_t)n] = out.p[(size_t)j].db;
                nearSlow[(size_t)n++] = out.p[(size_t)j].slowDb;
            }
        }
        // The slow spectrum gives a second, steadier opinion: noise peaks average out in it, partials do not.
        float slowContext = p.db - p.prominence + 4.0f;
        p.context = slowContext;
        if (n >= 2)
        {
            const int k = (3 * n) / 4 - (n % 4 == 0 ? 1 : 0);
            std::nth_element (near.begin(), near.begin() + k, near.begin() + n);
            p.context = std::max (p.context, near[(size_t)k]);
            std::nth_element (nearSlow.begin(), nearSlow.begin() + k, nearSlow.begin() + n);
            slowContext = std::max (slowContext, nearSlow[(size_t)k]);
        }
        p.excess = std::max (p.db - p.context, std::min (p.slowDb, p.db) - slowContext);
    }
    extractBroad (set, quality, lowHz, highHz, out);
    std::sort (out.p.begin(), out.p.begin() + out.count, [] (const Peak& a, const Peak& b) { return a.prominence > b.prominence; });
}

void PeakExtractor::extractBroad (const SpectrumSet& set, Quality quality, double lowHz, double highHz, PeakList& out) noexcept
{
    constexpr int perOct = 48, N = perOct * 10;
    const auto lim = regionLimits (quality);
    std::array<float, N> level;
    auto hz = [] (double i)
    {
        return 20.0 * std::exp2 (i / perOct);
    };
    auto specFor = [&] (double f) -> const Spectrum&
    {
        return set[f < lim[0] ? 2 : f < lim[1] ? 1 : 0];
    };
    for (int i = 0; i < N; ++i)
    {
        const double f = hz (i);
        const auto& s = specFor (f);
        const int k0 = std::max (1, (int)std::lround (f * 0.9904 / s.binHz)),
                  k1 = std::min ((int)s.slow.size() - 1, std::max (k0, (int)std::lround (f * 1.0097 / s.binHz)));
        double acc = 0;
        for (int k = k0; k <= k1; ++k)
            acc += s.slow[(size_t)k];
        // normalised to power per Hz so that levels are continuous across FFT sizes
        level[(size_t)i] = powToDb (acc / (k1 - k0 + 1) / s.binHz);
    }
    const int i0 = std::max (4, (int)(perOct * std::log2 (std::max (lowHz, 40.0) / 20))),
              i1 = std::min (N - 5, (int)(perOct * std::log2 (highHz / 20)));
    for (int i = i0; i <= i1; ++i)
    {
        const float c = level[(size_t)i];
        bool top = c > -110;
        for (int j = 1; j <= 4 && top; ++j)
            top = c > level[(size_t)(i - j)] && c >= level[(size_t)(i + j)];
        if (! top)
            continue;
        const int a = std::max (0, i - 28), b = std::min (N - 1, i + 28), n = b - a + 1;
        std::array<float, 57> tmp;
        std::copy (level.begin() + a, level.begin() + b + 1, tmp.begin());
        std::nth_element (tmp.begin(), tmp.begin() + n / 2, tmp.begin() + n);
        const float prom = c - tmp[(size_t)n / 2];
        if (prom < 5)
            continue;
        double l = i, r = i;
        for (int j = i; j > a; --j)
            if (level[(size_t)j - 1] < c - 3)
            {
                l = j - (level[(size_t)j] - (c - 3)) / (double)(level[(size_t)j] - level[(size_t)j - 1]);
                break;
            }
            else
                l = j - 1;
        for (int j = i; j < b; ++j)
            if (level[(size_t)j + 1] < c - 3)
            {
                r = j + (level[(size_t)j] - (c - 3)) / (double)(level[(size_t)j] - level[(size_t)j + 1]);
                break;
            }
            else
                r = j + 1;
        const double fl = hz (l), fr = hz (r), fc = hz (0.5 * (l + r));
        const auto& s = specFor (fc);
        if (fr - fl < 3.0 * s.binHz)
            continue; // narrower than the lobe of a sine: short-term path handles it

        const int k0 = std::max (1, (int)(fl / s.binHz)), k1 = std::min ((int)s.slow.size() - 1, (int)std::ceil (fr / s.binHz));
        double sum = 0, peak = 0, sq = 0, ref = 1e-30;
        for (int k = k0; k <= k1; ++k)
        {
            const double v = s.slow[(size_t)k];
            sum += v;
            peak = std::max (peak, v);
            sq += s.slowSq[(size_t)k];
            ref += v * v;
        }
        if (sq / ref > 3.0)
            continue; // not stationary: a passing sweep or a burst
        if (peak * 1.5 > 0.55 * sum)
            continue; // energy sits in one line: tonal
        double now = 0;
        for (int k = k0; k <= k1; ++k)
            now += s.power[(size_t)k];

        Peak p;
        p.freq = fc;
        p.binHz = s.binHz;
        p.lag = 0.6;
        p.window = s.windowSeconds;
        p.q = (float)std::clamp (fc / (fr - fl), 0.5, 100.0);
        if (p.q < 1.5)
            continue;
        p.db = powToDb (0.5 * (now + sum) / 1.5);
        p.prominence = p.excess = prom;
        p.contrast = prom;
        p.snr = prom + 8;
        p.context = p.db - prom;
        p.excess *= 1.15f; // averaging makes this estimate more trustworthy
        int m = 0;
        for (int j = 0; j < out.count; ++j)
            if (const double f = out.p[(size_t)j].freq; f < fl * 0.97 || f > fr * 1.03)
                out.p[(size_t)m++] = out.p[(size_t)j];
        out.count = m;
        if (out.count < kMaxPeaks)
            out.p[(size_t)out.count++] = p;
    }
}
}
