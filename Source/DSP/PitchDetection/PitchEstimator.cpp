#include "PitchEstimator.h"

namespace rh
{
static constexpr int kAcFrame = 4096, kAcFft = 8192;

void PitchEstimator::prepare (double rate)
{
    fs = rate;
    fft.prepare (kAcFft);
    x.assign (kAcFft, 0);
    re.assign (kAcFft / 2 + 1, 0);
    im = re;
    ac.assign (kAcFft / 2 + 1, 0);
    reset();
}

void PitchEstimator::reset()
{
    tracked = {};
    out = {};
    acHz = acClarity = 0;
}

void PitchEstimator::autocorrelate (const SpectralAnalyzer& w) noexcept
{
    std::fill (x.begin(), x.end(), 0.0);
    w.copyRecent (x.data(), kAcFrame);
    double energy = 0;
    for (int i = 0; i < kAcFrame; ++i)
        energy += x[(size_t)i] * x[(size_t)i];
    acClarity = 0;
    if (energy < 1e-8 * kAcFrame)
        return;

    fft.forward (x.data(), re.data(), im.data());
    // Running-sum normaliser needs the waveform, so evaluate it before x is reused.
    const int maxLag = std::min (kAcFrame / 2 + 100, (int)(fs / 26.0)), minLag = (int)(fs / 2200.0);
    double m = 2 * energy;
    for (int lag = 0; lag <= maxLag; ++lag)
    {
        ac[(size_t)lag] = m;
        const double a = x[(size_t)lag], b = x[(size_t)(kAcFrame - 1 - lag)];
        m -= a * a + b * b;
    }
    // The power spectrum is real and even, so a forward transform is its own inverse up to scale.
    for (int k = 0; k <= kAcFft / 2; ++k)
    {
        const double p = re[(size_t)k] * re[(size_t)k] + im[(size_t)k] * im[(size_t)k];
        x[(size_t)k] = p;
        if (k > 0 && k < kAcFft / 2)
            x[(size_t)(kAcFft - k)] = p;
    }
    fft.forward (x.data(), re.data(), im.data());
    for (int lag = 0; lag <= maxLag; ++lag)
        ac[(size_t)lag] = ac[(size_t)lag] > 1e-12 ? 2.0 * re[(size_t)lag] / kAcFft / ac[(size_t)lag] : 0.0;

    double best = 0;
    int lag = 1;
    while (lag < maxLag && ac[(size_t)lag] > 0)
        ++lag; // leave the zero-lag lobe
    const int start = std::max (lag, minLag);
    for (int i = start; i < maxLag; ++i)
        best = std::max (best, ac[(size_t)i]);
    for (int i = std::max (start, 1); i < maxLag; ++i)
    {
        const double a = ac[(size_t)i - 1], b = ac[(size_t)i], c = ac[(size_t)i + 1];
        if (b > 0.9 * best && b >= a && b >= c)
        {
            const double den = a - 2 * b + c, off = std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0;
            acHz = fs / (i + off);
            acClarity = std::clamp (b, 0.0, 1.0);
            break;
        }
    }
}

void PitchEstimator::process (const PeakList& peaks, const SpectralAnalyzer& waveform, double dt, bool lock) noexcept
{
    if (lock && out.count > 0)
        return;
    autocorrelate (waveform);

    struct P
    {
        double f, a, tol;
    };

    std::array<P, 48> ps;
    int n = 0;
    float top = kSilenceDb;
    for (int i = 0; i < peaks.count; ++i)
        top = std::max (top, peaks.p[(size_t)i].db);
    for (int i = 0; i < peaks.count && n < (int)ps.size(); ++i) // the list is sorted by prominence
    {
        const auto& k = peaks.p[(size_t)i];
        if (k.prominence < 12 || k.db < top - 55 || k.db < -95)
            continue;
        ps[(size_t)n++] = { k.freq, std::clamp ((k.db - (top - 60.0)) / 60.0, 0.0, 1.0),
                            std::max (18.0, 1200.0 / std::log (2.0) * 0.3 * k.binHz / k.freq) };
    }

    std::array<Pitch, kMaxPitches> found{};
    int nf = 0;
    double firstScore = 0;
    std::array<double, 48> amp{};
    for (int i = 0; i < n; ++i)
        amp[(size_t)i] = ps[(size_t)i].a;

    while (nf < kMaxPitches && n >= 3)
    {
        double bestScore = 0, bestF = 0, bestConf = 0;
        int bestHits = 0;
        uint64_t bestMask = 0;
        for (int i = 0; i < std::min (n, 20); ++i)
        {
            if (amp[(size_t)i] < 0.15)
                continue;
            for (int div = 1; div <= 6; ++div)
            {
                const double f0 = ps[(size_t)i].f / div;
                if (f0 < 27 || f0 > 2200)
                    continue;
                double hitW = 0, missW = 0, pendW = 0, score = 0, num = 0, den = 0;
                int hits = 0, oddHits = 0;
                uint64_t used = 0;
                for (int h = 1; h <= 12 && f0 * h < 12000; ++h)
                {
                    const double w = 1.0 / std::sqrt ((double)h);
                    int m = -1;
                    double dBest = 1e9;
                    for (int j = 0; j < n; ++j)
                    {
                        const double d = std::abs (centsBetween (ps[(size_t)j].f, f0 * h));
                        if (d < ps[(size_t)j].tol && d < dBest)
                        {
                            dBest = d;
                            m = j;
                        }
                    }
                    if (m >= 0)
                    {
                        const auto jm = (size_t)m;
                        missW += pendW;
                        pendW = 0;
                        hitW += w;
                        ++hits;
                        oddHits += h & 1;
                        used |= 1ull << jm;
                        score += w * amp[jm];
                        num += w * ps[jm].f / h;
                        den += w;
                    }
                    else
                        pendW += w; // counts as missing only if a higher harmonic exists
                }
                if (hits < 3 || oddHits < 1)
                    continue;
                score -= 0.6 * missW;
                const double conf = hitW / (hitW + missW) * std::min (1.0, hits / 4.0 + 0.1);
                if (score > bestScore && conf > 0.5)
                {
                    bestScore = score;
                    bestF = num / den;
                    bestConf = conf;
                    bestHits = hits;
                    bestMask = used;
                }
            }
        }
        if (bestScore <= 0 || bestScore < 0.25 * firstScore)
            break;
        if (nf == 0)
            firstScore = bestScore;
        double c = bestConf;
        if (acClarity > 0.5 && std::abs (centsBetween (acHz, bestF)) < 40)
            c = 1 - (1 - c) * (1 - 0.7 * acClarity);
        found[(size_t)nf++] = { bestF, c, bestHits, 0 };
        for (int j = 0; j < n; ++j)
            if (bestMask >> j & 1)
                amp[(size_t)j] *= 0.25;
    }

    // Temporal confirmation
    std::array<bool, kMaxPitches> taken{};
    for (auto& t : tracked)
    {
        if (t.hz <= 0)
            continue;
        int m = -1;
        double d = 60;
        for (int i = 0; i < nf; ++i)
            if (const double e = std::abs (centsBetween (found[(size_t)i].hz, t.hz)); ! taken[(size_t)i] && e < d)
            {
                d = e;
                m = i;
            }
        if (m >= 0)
        {
            const auto& f = found[(size_t)m];
            taken[(size_t)m] = true;
            t.hz *= std::pow (f.hz / t.hz, 0.5);
            t.harmonics = f.harmonics;
            ++t.age;
            t.confidence += (f.confidence - t.confidence) * onePole (dt, 0.05);
        }
        else
        {
            t.confidence -= t.confidence * onePole (dt, 0.12);
            if (t.confidence < 0.15)
                t = {};
        }
    }
    for (int i = 0; i < nf; ++i)
        if (! taken[(size_t)i])
            for (auto& t : tracked)
                if (t.hz <= 0)
                {
                    t = found[(size_t)i];
                    t.confidence *= 0.3;
                    break;
                }

    out.count = 0;
    out.periodicity = acClarity;
    out.periodicHz = acHz;
    auto sorted = tracked;
    std::sort (sorted.begin(), sorted.end(), [] (const Pitch& a, const Pitch& b) { return a.confidence > b.confidence; });
    for (const auto& t : sorted)
        if (t.hz > 0 && t.age >= 2 && t.confidence > 0.35 && out.count < kMaxPitches)
            out.p[(size_t)out.count++] = t;
}
}
