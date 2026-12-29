#pragma once
#include "../FFT/RealFFT.h"
#include <vector>

namespace rh
{
inline constexpr std::array<int, kNumRes> kFftSizes{ 2048, 8192, 16384 };
inline constexpr int kGridPerOct = 24;
inline constexpr int kGrid = kGridPerOct * 10 + 1; // 20 Hz .. 20.48 kHz

inline double gridHz (int i)
{
    return 20.0 * std::pow (2.0, (double)i / kGridPerOct);
}

inline double gridPos (double hz)
{
    return kGridPerOct * std::log2 (std::max (hz, 1.0) / 20.0);
}

/** One resolution of one analysis source. Levels are dBFS: a full-scale sine reads 0 dB. */
struct Spectrum
{
    int fftSize = 0;
    double binHz = 1, lagSeconds = 0, windowSeconds = 0, mainLobeBins = 1.44;
    std::vector<float> power, db; // short-term averaged spectrum
    std::vector<float> slow;      // power averaged over about 1.2 s
    std::vector<float> slowSq;    // same average of power^2; slowSq/slow^2 is 1 for a tone, 2 for noise, larger for sweeps and bursts
    std::array<float, kGrid> baselineDb{}, noiseDb{}; // local median and minimum-tracked floor

    static float grid (const std::array<float, kGrid>& g, double hz)
    {
        const double p = std::clamp (gridPos (hz), 0.0, (double)kGrid - 1.001);
        const auto i = (size_t)p;
        return (float)lerp (g[i], g[i + 1], p - (double)i);
    }

    /** Highest level within +-bins of hz. */
    float levelNear (double hz, int bins = 2) const
    {
        const int c = (int)std::lround (hz / binHz), n = (int)db.size();
        float m = kSilenceDb;
        for (int i = std::max (1, c - bins); i <= std::min (n - 1, c + bins); ++i)
            m = std::max (m, db[(size_t)i]);
        return m;
    }
};

using SpectrumSet = std::array<Spectrum, kNumRes>;

/** ENGINE 02: three simultaneous FFT resolutions with averaging, baseline and noise floor.
    Lives entirely on the analysis thread. */
class SpectralAnalyzer
{
public:
    void prepare (double analysisRate);
    void reset ();
    void setWindow (WindowType);
    void push (const float* x, int n) noexcept;

    /** Computes the instantaneous power spectra of the most recent samples. */
    void transform (int resMask = 7) noexcept;

    const std::vector<double>& instantPower (int res) const { return inst[(size_t)res]; }

    /** Latest n samples, oldest first (n <= 16384). */
    void copyRecent (double* dst, int n) const noexcept;

    /** Averages instantaneous power into `set`. If b is given the per-bin maximum of both sources is used. */
    static void accumulate (SpectrumSet& set, const SpectralAnalyzer& a, const SpectralAnalyzer* b, double dt, Quality q,
                            WindowType w) noexcept;
    static void prepareSet (SpectrumSet&, double analysisRate);

private:
    double fs = 48000;
    WindowType win = WindowType::Hann;
    std::array<RealFFT, kNumRes> fft;
    std::array<std::vector<double>, kNumRes> window, inst;
    std::vector<double> buf, re, im;
    std::vector<float> ring;
    size_t wp = 0;
};
}
