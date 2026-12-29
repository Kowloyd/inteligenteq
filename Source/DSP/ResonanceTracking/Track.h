#pragma once
#include "../Common/Types.h"

namespace rh
{
/** Temporal record of one spectral peak: the evidence used for classification. */
struct Track
{
    static constexpr int kHist = 64;

    struct Point
    {
        float logF, db;
    };

    uint32_t id = 0;          // 0 = free
    bool live = false;        // currently observed (or coasting through a short drop-out)
    double logF = 0, vel = 0; // log2 Hz and octaves/second at the time of the analysis window centre
    double slowLogF = 0;      // long average, used when the resonance does not move
    double outLogF = 0;       // latency-compensated output frequency
    double lag = 0, window = 0;
    double level = kSilenceDb, levelMean = kSilenceDb, levelVar = 0, levelMax = kSilenceDb, prominence = 0, contrast = 0;
    double excess = 0, context = kSilenceDb, snr = 0, q = 10;
    double age = 0, runLength = 0, gap = 0, totalTime = 0; // seconds
    int occurrences = 1;
    double jitterCents = 0;
    double motion = 0; // 0..1, smoothed evidence of continuous frequency movement
    double harmonicity = 0;
    int harmonic = 0;
    double pitchHz = 0, seriesExcess = 0;
    std::array<uint8_t, 12> noteSeen{}; // pitch classes under which this resonance re-appeared
    double confidence = 0, importance = 0, maskingMargin = 0;
    ResonanceClass cls = ResonanceClass::Transient;
    double suggestedReduction = 0, suggestedQ = 8, suggestedThreshold = -30;
    int shared = 0; // how many other plugin instances report the same frequency
    std::array<Point, kHist> hist{};
    int histCount = 0;
    double histTime = 0;

    double freq () const { return std::exp2 (outLogF); }

    int noteDiversity () const
    {
        int n = 0;
        for (auto v : noteSeen)
            n += v > 0;
        return n;
    }

    void addHistory (double dt)
    {
        histTime += dt;
        if (histTime < 0.02)
            return;
        histTime = 0;
        hist[(size_t)(histCount++ % kHist)] = { (float)logF, (float)level };
    }

    const Point& histAt (int back) const { return hist[(size_t)((histCount - 1 - back + kHist * 1024) % kHist)]; }

    int histSize () const { return std::min (histCount, kHist); }
};
}
