#pragma once
#include "../Common/Types.h"
#include <atomic>

namespace rh
{
/** Peak (with decay) and RMS meter. Written by the audio thread, read by the GUI. */
class LevelMeter
{
public:
    void prepare (double sr)
    {
        fs = sr;
        reset();
    }

    void reset ()
    {
        pk = ms = 0;
        peakDb = rmsDb = kSilenceDb;
    }

    void process (const double* x, int n) noexcept
    {
        double p = 0, s = 0;
        for (int i = 0; i < n; ++i)
        {
            p = std::max (p, std::abs (x[i]));
            s += x[i] * x[i];
        }
        const double dt = n / fs;
        pk = std::max (p, pk * std::exp (-dt / 0.35));
        ms += (s / std::max (1, n) - ms) * onePole (dt, 0.3);
        peakDb.store ((float)gainToDb (pk), std::memory_order_relaxed);
        rmsDb.store (powToDb (ms), std::memory_order_relaxed);
    }

    std::atomic<float> peakDb{ kSilenceDb }, rmsDb{ kSilenceDb };

private:
    double fs = 48000, pk = 0, ms = 0;
};

/** ENGINE 01: smoothed input gain and first-order DC blocker (-3 dB at 3 Hz). */
class InputConditioner
{
public:
    void prepare (double sr)
    {
        gainCoef = onePole (1.0 / sr, 0.02);
        r = std::exp (-2.0 * kPi * 3.0 / sr);
        dcCoef = gainCoef;
        reset();
    }

    void reset ()
    {
        x1 = y1 = {};
        gain = -1;
        dcMix = -1;
    }

    void process (double* const* ch, int numCh, int n, double gainDb, bool dcOn) noexcept
    {
        const double target = dbToGain (gainDb), dcT = dcOn ? 1.0 : 0.0;
        if (gain < 0)
        {
            gain = target;
            dcMix = dcT;
        }
        for (int i = 0; i < n; ++i)
        {
            gain += (target - gain) * gainCoef;
            dcMix += (dcT - dcMix) * dcCoef;
            for (int c = 0; c < numCh; ++c)
            {
                double x = ch[c][i];
                if (! std::isfinite (x))
                    x = 0; // never let a bad host buffer poison filter state
                const double y = x - x1[(size_t)c] + r * y1[(size_t)c];
                x1[(size_t)c] = x;
                y1[(size_t)c] = std::abs (y) < 1e-20 ? 0.0 : y;
                ch[c][i] = (x + (y - x) * dcMix) * gain;
            }
        }
    }

private:
    std::array<double, 2> x1{}, y1{};
    double gain = -1, dcMix = -1, gainCoef = 0, dcCoef = 0, r = 0;
};
}
