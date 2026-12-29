#pragma once
#include "../Common/Types.h"

namespace rh
{
/** ENGINE 10: click-free selection between the five monitoring taps.
      Processed  = final output (mix, loudness compensation, output trim)
      Removed    = conditioned input - filtered signal, i.e. exactly what the filters took away (x mix)
      Difference = conditioned input - processed output before the output trim (also contains makeup gain)
      Input      = conditioned input
      Output     = processed output before the output trim, level-comparable with Input
    The boost only applies to Removed/Difference and is followed by a soft limiter that is
    transparent below -3 dBFS, so the unboosted monitors are sample accurate. */
class DeltaMonitor
{
public:
    void prepare (double sr)
    {
        c = onePole (1.0 / sr, 0.008);
        reset();
    }

    void reset ()
    {
        w = {};
        first = true;
    }

    void beginSample (MonitorMode m, double boostDb) noexcept
    {
        if (m != lastMode || std::abs (boostDb - lastBoost) > 1e-9)
        {
            lastMode = m;
            lastBoost = boostDb;
            boostT = dbToGain (boostDb);
            settled = false;
        }
        if (first)
        {
            w = {};
            w[(size_t)m] = 1;
            boost = boostT;
            first = false;
            settled = true;
        }
        if (settled)
            return;
        double err = std::abs (boostT - boost);
        for (size_t i = 0; i < w.size(); ++i)
        {
            const double t = i == (size_t)m ? 1 : 0;
            w[i] += (t - w[i]) * c;
            err += std::abs (t - w[i]);
        }
        boost += (boostT - boost) * c;
        if (err < 1e-6)
        {
            w = {};
            w[(size_t)m] = 1;
            boost = boostT;
            settled = true;
        }
    }

    double select (double dry, double filtered, double preTrim, double final, double mix) const noexcept
    {
        double y = w[0] * final + w[3] * dry + w[4] * preTrim;
        if (w[1] + w[2] > 0)
            y += limit ((w[1] * mix * (dry - filtered) + w[2] * (dry - preTrim)) * boost);
        return y;
    }

private:
    static double limit (double x) noexcept
    {
        const double a = std::abs (x), t = 0.7079;
        return a <= t ? x : std::copysign (t + (0.98 - t) * std::tanh ((a - t) / (0.98 - t)), x);
    }

    std::array<double, 5> w{};
    double c = 0.01, boost = 1, boostT = 1, lastBoost = -1e9;
    MonitorMode lastMode = MonitorMode::Processed;
    bool first = true, settled = false;
};
}
