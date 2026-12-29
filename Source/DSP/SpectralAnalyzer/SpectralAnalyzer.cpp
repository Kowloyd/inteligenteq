#include "SpectralAnalyzer.h"

namespace rh
{
void SpectralAnalyzer::prepare (double rate)
{
    fs = rate;
    for (size_t r = 0; r < kNumRes; ++r)
    {
        fft[r].prepare (kFftSizes[r]);
        window[r].resize ((size_t)kFftSizes[r]);
        inst[r].assign ((size_t)kFftSizes[r] / 2 + 1, 0.0);
    }
    buf.assign (16384, 0);
    re.assign (8193, 0);
    im.assign (8193, 0);
    ring.assign (16384, 0.0f);
    setWindow (win);
    reset();
}

void SpectralAnalyzer::reset()
{
    std::fill (ring.begin(), ring.end(), 0.0f);
    wp = 0;
}

void SpectralAnalyzer::setWindow (WindowType t)
{
    win = t;
    for (auto& w : window)
    {
        double sum = 0;
        const auto n = (double)w.size();
        for (size_t i = 0; i < w.size(); ++i)
        {
            const double x = 2 * kPi * (double)i / n;
            w[i] = t == WindowType::Hann ? 0.5 - 0.5 * std::cos (x)
                                         : 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2 * x) - 0.01168 * std::cos (3 * x);
            sum += w[i];
        }
        for (auto& v : w)
            v *= 2.0 / sum;
    }
}

void SpectralAnalyzer::push (const float* x, int n) noexcept
{
    for (int i = 0; i < n; ++i)
    {
        ring[wp] = x[i];
        wp = (wp + 1) & 16383;
    }
}

void SpectralAnalyzer::copyRecent (double* dst, int n) const noexcept
{
    size_t p = (wp + 16384 - (size_t)n) & 16383;
    for (int i = 0; i < n; ++i)
    {
        dst[i] = ring[p];
        p = (p + 1) & 16383;
    }
}

void SpectralAnalyzer::transform (int mask) noexcept
{
    for (size_t r = 0; r < kNumRes; ++r)
    {
        if (! (mask & (1 << r)))
            continue;
        const int n = kFftSizes[r];
        copyRecent (buf.data(), n);
        for (int i = 0; i < n; ++i)
            buf[(size_t)i] *= window[r][(size_t)i];
        fft[r].forward (buf.data(), re.data(), im.data());
        for (size_t k = 0; k <= (size_t)n / 2; ++k)
            inst[r][k] = re[k] * re[k] + im[k] * im[k];
    }
}

void SpectralAnalyzer::prepareSet (SpectrumSet& set, double rate)
{
    for (size_t r = 0; r < kNumRes; ++r)
    {
        auto& s = set[r];
        s.fftSize = kFftSizes[r];
        s.binHz = rate / s.fftSize;
        s.windowSeconds = s.fftSize / rate;
        s.power.assign ((size_t)s.fftSize / 2 + 1, 0.0f);
        s.db.assign (s.power.size(), kSilenceDb);
        s.slow.assign (s.power.size(), 0.0f);
        s.slowSq = s.slow;
        s.baselineDb.fill (kSilenceDb);
        s.noiseDb.fill (kSilenceDb);
    }
}

void SpectralAnalyzer::accumulate (SpectrumSet& set, const SpectralAnalyzer& a, const SpectralAnalyzer* b, double dt, Quality q,
                                   WindowType w) noexcept
{
    static constexpr double tau[2][kNumRes]{ { 0.030, 0.020, 0.0 }, { 0.090, 0.040, 0.0 } };
    const auto slowC = (float)onePole (dt, 1.2);
    for (size_t r = 0; r < kNumRes; ++r)
    {
        auto& s = set[r];
        const double t = tau[(size_t)q][r];
        const auto c = (float)onePole (dt, t);
        s.lagSeconds = 0.5 * s.windowSeconds + t;
        s.mainLobeBins = w == WindowType::Hann ? 1.44 : 1.90;
        const auto& pa = a.inst[r];
        for (size_t k = 0; k < s.power.size(); ++k)
        {
            const double p = b ? std::max (pa[k], b->inst[r][k]) : pa[k];
            s.power[k] += c * ((float)p - s.power[k]);
            s.db[k] = powToDb (s.power[k]);
            s.slow[k] += slowC * ((float)p - s.slow[k]);
            s.slowSq[k] += slowC * ((float)(p * p) - s.slowSq[k]);
        }

        // Average dB in 1/24-octave cells, then a running median (local spectral context) and
        // 25th percentile (noise floor input). Narrow peaks influence neither.
        std::array<float, kGrid> cell;
        for (int i = 0; i < kGrid; ++i)
        {
            const double f = gridHz (i), lo = f * 0.98566 / s.binHz, hi = f * 1.01455 / s.binHz;
            const int k0 = (int)std::ceil (lo), k1 = std::min ((int)hi, (int)s.db.size() - 1);
            if (k1 > k0)
            {
                float acc = 0;
                for (int k = k0; k <= k1; ++k)
                    acc += s.db[(size_t)k];
                cell[(size_t)i] = acc / (float)(k1 - k0 + 1);
            }
            else
            {
                const double p = std::min (f / s.binHz, (double)s.db.size() - 1.001);
                const auto k = (size_t)p;
                cell[(size_t)i] = (float)lerp (s.db[k], s.db[k + 1], p - (double)k);
            }
        }
        const double fall = onePole (dt, 0.15), rise = 3.0 * dt; // floor may rise at 3 dB/s
        for (int i = 0; i < kGrid; ++i)
        {
            const int lo = std::max (0, i - 14), hi = std::min (kGrid - 1, i + 14);
            std::array<float, 29> tmp;
            const int n = hi - lo + 1;
            std::copy (cell.begin() + lo, cell.begin() + hi + 1, tmp.begin());
            std::nth_element (tmp.begin(), tmp.begin() + n / 2, tmp.begin() + n);
            s.baselineDb[(size_t)i] = tmp[(size_t)n / 2];
            std::nth_element (tmp.begin(), tmp.begin() + n / 4, tmp.begin() + n / 2 + 1);
            const float p25 = tmp[(size_t)n / 4];
            auto& nf = s.noiseDb[(size_t)i];
            nf = p25 < nf ? (float)(nf + (p25 - nf) * fall) : (float)std::min<double> (p25, nf <= kSilenceDb + 1 ? p25 : nf + rise);
        }
    }
}
}
