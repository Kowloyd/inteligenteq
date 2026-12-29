#pragma once
#include "../PitchDetection/PitchEstimator.h"

namespace rh
{
/** Relationship of one spectral peak to the currently detected pitches. */
struct HarmonicRelation
{
    double harmonicity = 0; // 0..1 likelihood that the peak is a partial of a detected pitch
    int harmonic = 0;       // 1 = fundamental
    double pitchHz = 0;
    double excessOverSeries = 0; // dB above the level expected from neighbouring partials
};

/** ENGINE 04 (protection part): tells musical partials apart from resonances that merely
    coincide with one, by comparing the partial with its neighbours in the harmonic series. */
class HarmonicAnalyzer
{
public:
    static HarmonicRelation analyse (const Peak& p, const PitchSet& pitches, const SpectrumSet& set, Quality q) noexcept
    {
        HarmonicRelation best;
        for (int i = 0; i < pitches.count; ++i)
        {
            const auto& pt = pitches.p[(size_t)i];
            const int h = (int)std::lround (p.freq / pt.hz);
            if (h < 1 || h > 16)
                continue;
            const double dev = std::abs (centsBetween (p.freq, h * pt.hz));
            const double tol = std::max (std::min (30.0, 0.25 * 1200.0 / h), 1731.0 * 0.35 * p.binHz / p.freq);
            if (dev > tol)
                continue;
            const double score = pt.confidence * (1.0 - 0.5 * dev / tol);
            if (score <= best.harmonicity)
                continue;
            best.harmonicity = score;
            best.harmonic = h;
            best.pitchHz = pt.hz;
            const double up = level (set, q, pt.hz * (h + 1));
            if (h == 1)
                best.excessOverSeries = p.db - std::max (up, (double)level (set, q, pt.hz * 3)) - 6.0;
            else
                best.excessOverSeries = p.db - 0.5 * (level (set, q, pt.hz * (h - 1)) + up);
        }
        return best;
    }

private:
    static float level (const SpectrumSet& s, Quality q, double hz) noexcept
    {
        const auto l = PeakExtractor::regionLimits (q);
        return s[hz < l[0] ? 2 : hz < l[1] ? 1 : 0].levelNear (hz, 2);
    }
};
}
