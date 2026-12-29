#pragma once
#include "../ResonanceTracking/Track.h"
#include "../SpectralAnalyzer/SpectralAnalyzer.h"

namespace rh
{
/** Simultaneous masking estimate in the Bark domain (spreading slopes -27 / -12 dB per Bark). */
class MaskingModel
{
public:
    void prepare (const Spectrum& s)
    {
        index.resize (s.power.size());
        for (size_t k = 0; k < index.size(); ++k)
            index[k] = (uint8_t)std::min (25.0, bark ((double)k * s.binHz));
    }

    void update (const Spectrum& s) noexcept
    {
        band = {};
        for (size_t k = 2; k < s.power.size(); ++k)
            band[index[k]] += s.power[k];
    }

    /** dB by which a peak exceeds the threshold produced by everything except itself. */
    double margin (const Spectrum& s, double hz, double db) const noexcept
    {
        auto b = band;
        const int w = std::max (3, (int)(hz * 0.03 / s.binHz)), c = (int)std::lround (hz / s.binHz);
        for (int k = std::max (2, c - w); k <= std::min ((int)index.size() - 1, c + w); ++k)
            b[index[(size_t)k]] = std::max (0.0, b[index[(size_t)k]] - s.power[(size_t)k]);
        double thr = 1e-14;
        const double z0 = bark (hz);
        for (size_t i = 0; i < b.size(); ++i)
        {
            const double dz = z0 - ((double)i + 0.5);
            const double att = 8.0 + (dz < 0 ? 27.0 * std::max (0.0, -dz - 0.5) : 12.0 * std::max (0.0, dz - 0.5));
            thr += b[i] * std::pow (10.0, -att * 0.1);
        }
        return db - 10 * std::log10 (thr);
    }

private:
    static double bark (double hz) { return 13 * std::atan (0.00076 * hz) + 3.5 * std::atan ((hz / 7500) * (hz / 7500)); }

    std::vector<uint8_t> index;
    std::array<double, 26> band{};
};

/** Turns track evidence into class, confidence, importance and suggested correction. */
class ResonanceClassifier
{
public:
    static void classify (Track&, const EngineParams&, double memoryBonus) noexcept;
};
}
