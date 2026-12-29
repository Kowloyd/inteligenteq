#pragma once
#include "../Common/Types.h"
#include <vector>

namespace rh
{
/** Power-of-two real FFT (radix-2 complex FFT of half length plus split step).
    prepare() allocates; forward() does not. */
class RealFFT
{
public:
    void prepare (int size)
    {
        n = size;
        m = size / 2;
        cosT.resize ((size_t)m);
        sinT.resize ((size_t)m);
        rev.resize ((size_t)m);
        zr.assign ((size_t)m, 0);
        zi.assign ((size_t)m, 0);
        for (int i = 0; i < m; ++i)
        {
            cosT[(size_t)i] = std::cos (2 * kPi * i / n);
            sinT[(size_t)i] = -std::sin (2 * kPi * i / n);
        }
        int bits = 0;
        while ((1 << bits) < m)
            ++bits;
        for (int i = 0; i < m; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b)
                if (i & (1 << b))
                    r |= 1 << (bits - 1 - b);
            rev[(size_t)i] = r;
        }
    }

    int size () const { return n; }

    /** in: n samples; re/im: n/2+1 bins. */
    void forward (const double* in, double* re, double* im) noexcept
    {
        for (int i = 0; i < m; ++i)
        {
            const auto r = (size_t)rev[(size_t)i];
            zr[r] = in[2 * i];
            zi[r] = in[2 * i + 1];
        }
        for (int len = 2; len <= m; len <<= 1)
        {
            const int half = len / 2, step = n / len; // twiddles are indexed for size n
            for (int s = 0; s < m; s += len)
                for (int k = 0, t = 0; k < half; ++k, t += step)
                {
                    const auto a = (size_t)(s + k), b = a + (size_t)half;
                    const double wr = cosT[(size_t)t], wi = sinT[(size_t)t];
                    const double xr = zr[b] * wr - zi[b] * wi, xi = zr[b] * wi + zi[b] * wr;
                    zr[b] = zr[a] - xr;
                    zi[b] = zi[a] - xi;
                    zr[a] += xr;
                    zi[a] += xi;
                }
        }
        re[0] = zr[0] + zi[0];
        im[0] = 0;
        re[m] = zr[0] - zi[0];
        im[m] = 0;
        for (int k = 1; k < m; ++k)
        {
            const auto a = (size_t)k, b = (size_t)(m - k);
            const double er = 0.5 * (zr[a] + zr[b]), ei = 0.5 * (zi[a] - zi[b]);
            const double or_ = 0.5 * (zi[a] + zi[b]), oi = -0.5 * (zr[a] - zr[b]);
            re[k] = er + or_ * cosT[a] - oi * sinT[a];
            im[k] = ei + or_ * sinT[a] + oi * cosT[a];
        }
    }

private:
    int n = 0, m = 0;
    std::vector<double> cosT, sinT, zr, zi;
    std::vector<int> rev;
};
}
