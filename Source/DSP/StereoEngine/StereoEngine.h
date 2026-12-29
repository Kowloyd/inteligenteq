#pragma once
#include "../Common/Types.h"
#include <atomic>

namespace rh
{
/** ENGINE 09: channel domain conversion, correlation measurement and gain linking. */
class StereoEngine
{
public:
    void prepare (double sr)
    {
        fs = sr;
        reset();
    }

    void reset ()
    {
        ll = rr = lr = 0;
        corr = 1;
        correlation = 1.0f;
    }

    static void encodeMS (double& a, double& b) noexcept
    {
        const double m = 0.5 * (a + b);
        b = 0.5 * (a - b);
        a = m;
    }

    static void decodeMS (double& a, double& b) noexcept
    {
        const double l = a + b;
        b = a - b;
        a = l;
    }

    void measure (double l2, double r2, double cross, double dt) noexcept
    {
        const double c = onePole (dt, 0.15);
        ll += (l2 - ll) * c;
        rr += (r2 - rr) * c;
        lr += (cross - lr) * c;
        const double den = std::sqrt (ll * rr);
        corr = den > 1e-10 ? std::clamp (lr / den, -1.0, 1.0) : 1.0;
        correlation.store ((float)corr, std::memory_order_relaxed);
    }

    /** 0 = channels fully independent, 1 = both follow the larger reduction. */
    double linkAmount (const EngineParams& p) const noexcept
    {
        double l = p.link;
        switch (p.stereoMode)
        {
        case StereoMode::Linked: return 1.0;
        case StereoMode::MidSide: return p.link;
        case StereoMode::Adaptive: l = lerp (p.link, 1.0, smoothstep (corr, 0.2, 0.8)); break;
        case StereoMode::DualMono: break;
        }
        // Correlated material carries a phantom image that unequal cuts would shift.
        return p.correlationProtection ? std::max (l, 0.9 * smoothstep (corr, 0.6, 0.95)) : l;
    }

    /** Applies linking; in M/S also limits the mid/side depth difference so width stays put. */
    static void link (double& a, double& b, double amount, const EngineParams& p) noexcept
    {
        const double m = std::max (a, b);
        a = lerp (a, m, amount);
        b = lerp (b, m, amount);
        if (p.stereoMode == StereoMode::MidSide && p.correlationProtection)
        {
            a = std::max (a, b - 9.0);
            b = std::max (b, a - 9.0);
        }
    }

    std::atomic<float> correlation{ 1.0f };

private:
    double fs = 48000, ll = 0, rr = 0, lr = 0, corr = 1;
};
}
