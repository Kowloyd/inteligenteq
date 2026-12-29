#pragma once
#include "../Common/Types.h"

namespace rh
{
/** ENGINE 08: limits what the filters may do together. Runs in the audio thread at control rate.
    Manually owned filters always receive the depth the user asked for; they consume the budget
    first and the automatic filters share what is left. */
class TransparencyEngine
{
public:
    struct Request
    {
        double logF = 10, q = 8, red = 0;
        bool user = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        reset();
    }

    void reset ()
    {
        fast = slow = 0;
        amount = 0;
    }

    /** Feeds the transient detector with the energy of one control block. */
    void detectTransient (double meanSquare, double dt, double protection) noexcept
    {
        fast += (meanSquare - fast) * onePole (dt, meanSquare > fast ? 0.0008 : 0.015);
        slow += (meanSquare - slow) * onePole (dt, meanSquare > slow ? 0.060 : 0.120);
        const double over = 10 * std::log10 ((fast + 1e-12) / (slow + 1e-12));
        const double t = smoothstep (over, 5, 11) * protection;
        amount += (t - amount) * onePole (dt, t > amount ? 0.0005 : 0.030);
    }

    double transientAmount () const { return amount; }

    void apply (std::array<Request, kMaxFilters>& r, const EngineParams& p) noexcept
    {
        double userSum = 0, autoSum = 0;
        for (auto& x : r)
            if (x.red > 0)
            {
                if (x.user)
                    userSum += x.red;
                else
                {
                    x.red *= 1 - 0.8 * amount;
                }
            }

        // Filter interaction: overlapping bells add up in dB, so cap the total depth at every centre.
        const double cap = std::max (1.0, p.maxReductionDb * (1.25 - 0.25 * p.transparency));
        std::array<double, kMaxFilters> scale;
        scale.fill (1.0);
        for (size_t i = 0; i < kMaxFilters; ++i)
        {
            if (r[i].red <= 0 || r[i].user)
                continue;
            double total = 0;
            for (size_t j = 0; j < kMaxFilters; ++j)
            {
                if (r[j].red <= 0)
                    continue;
                const double d = (r[i].logF - r[j].logF) * 1.386 * r[j].q; // 2 Q ln2 dlog2
                total += r[j].red / (1 + d * d);
            }
            if (total > cap)
                scale[i] = std::max (0.0, cap / total);
        }
        for (size_t i = 0; i < kMaxFilters; ++i)
        {
            r[i].red *= scale[i];
            if (! r[i].user)
                autoSum += r[i].red;
        }

        budget = std::max (0.0, p.budgetDb * (1.2 - 0.7 * p.transparency) - userSum);
        if (autoSum > budget && autoSum > 0)
            for (auto& x : r)
                if (! x.user)
                    x.red *= budget / autoSum;
    }

    /** Total depth (dB) the automatic filters were allowed in the last apply(). */
    double automaticBudget () const { return budget; }

private:
    double fs = 48000, fast = 0, slow = 0, amount = 0, budget = 0;
};

/** Optional slow makeup gain that restores the RMS level lost to the filters (0..+6 dB). */
class LoudnessCompensator
{
public:
    void reset ()
    {
        a = b = 0;
        gain = 1;
    }

    double update (double inMs, double outMs, double dt, bool on) noexcept
    {
        const double c = onePole (dt, 1.0);
        a += (inMs - a) * c;
        b += (outMs - b) * c;
        const double target = on && b > 1e-9 ? std::clamp (std::sqrt (a / b), 1.0, 2.0) : 1.0;
        gain += (target - gain) * onePole (dt, 0.25);
        return gain;
    }

private:
    double a = 0, b = 0, gain = 1;
};
}
