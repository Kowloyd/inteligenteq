#pragma once
#include "../Common/Types.h"

namespace rh
{
/** Topology-preserving (trapezoidal) state-variable filter. Unconditionally stable for g, k > 0,
    including while coefficients are modulated every sample. */
struct Svf
{
    double ic1 = 0, ic2 = 0;

    void reset () { ic1 = ic2 = 0; }

    /** Returns the band-pass state v1 (unnormalised). */
    inline double band (double x, double g, double k) noexcept
    {
        const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + g * a2 * v3;
        ic1 = 2 * v1 - ic1;
        ic2 = 2 * v2 - ic2;
        return v1;
    }

    void sanitise () noexcept
    {
        if (! std::isfinite (ic1) || ! std::isfinite (ic2))
            reset();
        if (std::abs (ic1) < 1e-20)
            ic1 = 0;
        if (std::abs (ic2) < 1e-20)
            ic2 = 0;
    }
};

/** Bell y = x + m*v1 with centre gain A^2. */
struct BellCoefs
{
    double g = 0.1, k = 1, m = 0;

    static double warp (double hz, double fs) { return std::tan (kPi * std::min (hz, fs * 0.49) / fs); }

    static BellCoefs make (double g, double q, double cutDb)
    {
        const double A = std::pow (10.0, -cutDb / 40.0), k = 1.0 / (q * A);
        return { g, k, k * (A * A - 1.0) };
    }

    /** Exact magnitude in dB at frequency hz; used by the GUI curve and the tests. */
    double magnitudeDb (double hz, double fs) const
    {
        const double w = warp (hz, fs), x = g * g - w * w, y = g * w; // s = jw, wc = g
        const double num = x * x + std::pow (y * (k + m), 2), den = x * x + std::pow (y * k, 2);
        return 10 * std::log10 (std::max (num, 1e-20) / std::max (den, 1e-20));
    }
};
}
