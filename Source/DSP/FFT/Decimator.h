#pragma once
#include "../Common/Types.h"
#include <vector>

namespace rh
{
/** Linear-phase FIR decimator (1x/2x/4x) used only on the analysis path so that the
    FFT resolution in Hz stays the same at 88.2-192 kHz as at 44.1/48 kHz. */
class Decimator
{
public:
    void prepare (int factor, double inRate)
    {
        d = factor;
        pos = 0;
        if (d == 1)
            return;
        const int len = 128 * d + 1;
        h.resize ((size_t)len);
        z.assign ((size_t)len * 2, 0.0f);
        const double fc = 0.5 * (20000.0 + (inRate / d - 20000.0)) / inRate;
        double sum = 0;
        for (int i = 0; i < len; ++i)
        {
            const double t = i - (len - 1) / 2.0, x = (double)i / (len - 1);
            const double w = 0.42 - 0.5 * std::cos (2 * kPi * x) + 0.08 * std::cos (4 * kPi * x);
            h[(size_t)i] = (float)(w * (std::abs (t) < 1e-9 ? 2 * fc : std::sin (2 * kPi * fc * t) / (kPi * t)));
            sum += h[(size_t)i];
        }
        for (auto& v : h)
            v = (float)(v / sum);
    }

    double delaySeconds (double inRate) const { return d == 1 ? 0.0 : 64.0 * d / inRate; }

    /** n must be a multiple of the factor. Returns the number of output samples. */
    int process (const float* in, float* out, int n) noexcept
    {
        if (d == 1)
        {
            std::copy (in, in + n, out);
            return n;
        }
        const size_t len = h.size();
        int o = 0;
        for (int i = 0; i < n; ++i)
        {
            z[pos] = z[pos + len] = in[i];
            if (++pos == len)
                pos = 0;
            if ((i + 1) % d == 0)
            {
                float acc = 0;
                const float* p = &z[pos];
                for (size_t k = 0; k < len; ++k)
                    acc += p[k] * h[k];
                out[o++] = acc;
            }
        }
        return o;
    }

private:
    int d = 1;
    size_t pos = 0;
    std::vector<float> h, z;
};
}
