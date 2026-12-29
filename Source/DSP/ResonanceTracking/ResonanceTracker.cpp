#include "ResonanceTracker.h"

namespace rh
{
void ResonanceTracker::process (const PeakList& pl, const PitchSet& pitches, const SpectrumSet& set, const EngineParams& prm,
                                double dt) noexcept
{
    struct Pair
    {
        float cost;
        int16_t t, p;
    };

    std::array<Pair, 1024> pairs;
    int np = 0;
    std::array<bool, kMaxPeaks> used{};
    std::array<bool, kMaxTracks> matched{};
    const double vmax = maxVelocity (prm.trackingSpeed);

    for (int t = 0; t < kMaxTracks; ++t)
    {
        auto& tr = tracks[(size_t)t];
        if (tr.id == 0)
            continue;
        const double pred = tr.logF + (tr.live ? tr.vel * (dt + tr.gap) : 0.0);
        for (int i = 0; i < pl.count && np < (int)pairs.size(); ++i)
        {
            const auto& pk = pl.p[(size_t)i];
            const double cents = std::abs (std::log2 (pk.freq) - pred) * 1200.0;
            double gate = std::max (30.0, 1731.0 * 0.8 * pk.binHz / pk.freq);
            if (tr.live)
                gate += 1200.0 * vmax * (dt + tr.gap);
            else
                gate = std::min (gate, 60.0);
            if (cents > gate)
                continue;
            pairs[(size_t)np++] = { (float)(cents / gate + 0.03 * std::abs (pk.db - tr.level) + (tr.live ? 0 : 0.5)), (int16_t)t,
                                    (int16_t)i };
        }
    }
    std::sort (pairs.begin(), pairs.begin() + np, [] (const Pair& a, const Pair& b) { return a.cost < b.cost; });
    for (int i = 0; i < np; ++i)
    {
        const auto t = (size_t)pairs[(size_t)i].t, p = (size_t)pairs[(size_t)i].p;
        if (matched[t] || used[p])
            continue;
        matched[t] = used[p] = true;
        hit (tracks[t], pl.p[p], pitches, set, prm, dt);
    }
    for (size_t t = 0; t < kMaxTracks; ++t)
        if (tracks[t].id && ! matched[t])
            miss (tracks[t], dt);

    for (int i = 0; i < pl.count; ++i)
    {
        const auto& pk = pl.p[(size_t)i];
        if (used[(size_t)i] || pk.prominence < 9 || pk.excess < 1)
            continue;
        const double lf = std::log2 (pk.freq);
        bool close = false;
        Track* slot = nullptr;
        double weakest = 1e9;
        for (auto& tr : tracks)
        {
            if (tr.id == 0)
            {
                if (weakest > -1)
                {
                    slot = &tr;
                    weakest = -1;
                }
                continue;
            }
            if (tr.live && std::abs (tr.logF - lf) * 1200 < 35)
            {
                close = true;
                break;
            }
            if (const double v = tr.confidence + (tr.live ? 0.5 : 0.0); v < 0.6 && v < weakest)
            {
                weakest = v;
                slot = &tr;
            }
        }
        if (close || slot == nullptr)
            continue;
        *slot = {};
        slot->id = nextId++;
        if (nextId == 0)
            nextId = 1;
        slot->logF = slot->slowLogF = slot->outLogF = lf;
        slot->level = slot->levelMean = slot->levelMax = pk.db;
        slot->excess = pk.excess;
        slot->context = pk.context;
        slot->q = pk.q;
        slot->snr = pk.snr;
        hit (*slot, pk, pitches, set, prm, dt);
    }
}

void ResonanceTracker::hit (Track& t, const Peak& p, const PitchSet& pitches, const SpectrumSet& set, const EngineParams& prm,
                            double dt) noexcept
{
    const double obs = std::log2 (p.freq), step = dt + t.gap;
    if (! t.live)
    {
        if (t.age > 0)
            ++t.occurrences;
        t.live = true;
        t.runLength = 0;
        t.vel = 0;
        t.logF = obs;
        t.level = p.db;
    }
    else if (p.db > t.levelMean + 15 && t.runLength > t.window + 0.15)
    {
        // A new, much stronger event at the frequency of a weak old track has to prove itself again.
        t.occurrences = 1;
        t.runLength = t.totalTime = 0;
        t.level = t.levelMean = t.levelMax = p.db;
    }
    const double alpha = lerp (0.25, 0.75, prm.trackingSpeed), beta = alpha * alpha / (2 - alpha);
    const double vmax = maxVelocity (prm.trackingSpeed);
    const double pred = t.logF + t.vel * step, r = obs - pred;
    t.logF = pred + alpha * r;
    t.vel = std::clamp (t.vel + beta * r / std::max (step, 1e-3) * 0.5, -vmax, vmax);
    t.jitterCents += (std::abs (r) * 1200 - t.jitterCents) * onePole (step, 0.25);
    t.lag = p.lag;
    t.window = p.window;
    t.gap = 0;
    t.age += step;
    t.runLength += step;
    t.totalTime += step;

    const double fast = onePole (step, 0.05), mid = onePole (step, 0.25), slow = onePole (step, 0.8);
    t.level += (p.db - t.level) * fast;
    // The onset ramp of the FFT window is not a property of the resonance: start the statistics after it.
    if (t.runLength < t.window + 0.15)
        t.levelMean = t.level;
    else
    {
        const double d = p.db - t.levelMean;
        t.levelMean += d * slow;
        t.levelVar += (d * d - t.levelVar) * slow;
    }
    t.levelMax = std::max (t.levelMax, (double)p.db);
    t.prominence += (p.prominence - t.prominence) * mid;
    t.contrast += (p.contrast - t.contrast) * mid;
    t.excess += (p.excess - t.excess) * mid;
    t.context += (p.context - t.context) * mid;
    t.snr += (p.snr - t.snr) * mid;
    t.q *= std::pow (p.q / t.q, mid);

    const auto rel = HarmonicAnalyzer::analyse (p, pitches, set, prm.quality);
    t.harmonicity += (rel.harmonicity - t.harmonicity) * onePole (step, rel.harmonicity > t.harmonicity ? 0.04 : 0.25);
    if (rel.harmonic > 0)
    {
        t.seriesExcess += (rel.excessOverSeries - t.seriesExcess) * (t.harmonic == 0 ? 1.0 : mid);
        t.harmonic = rel.harmonic;
        t.pitchHz = rel.pitchHz;
        if (const int n = noteFor (rel.pitchHz); n >= 0 && t.runLength > 0.1)
            t.noteSeen[(size_t)(n % 12)] = 1;
    }
    else if (t.harmonicity < 0.1)
        t.harmonic = 0;

    t.addHistory (step);
    updateMotion (t, step);
    const double slowTau = std::abs (t.slowLogF - t.logF) * 1200 > 60 ? 0.05 : 0.4;
    t.slowLogF += (t.logF - t.slowLogF) * (t.age < 0.2 ? 0.5 : onePole (step, slowTau));
    const double moving = t.logF + t.vel * std::min (t.lag, 0.12);
    t.outLogF = std::clamp (lerp (t.slowLogF, moving, smoothstep (t.motion, 0.25, 0.6)), std::log2 (kMinFreq), std::log2 (kMaxFreq));
}

void ResonanceTracker::miss (Track& t, double dt) noexcept
{
    t.gap += dt;
    if (t.live)
    {
        t.vel *= 1.0 - onePole (dt, 0.1);
        if (t.gap > kCoast)
        {
            t.live = false;
            t.vel = 0;
            if (t.age < 0.1)
                t = {};
        }
    }
    else if (t.gap > kDormant)
        t = {};
}

/** Movement needs a wide excursion *and* a smooth path; vibrato and estimation noise have a
    path length many times their range and are rejected. */
void ResonanceTracker::updateMotion (Track& t, double dt) noexcept
{
    const int n = std::min (t.histSize(), 40);
    double m = 0;
    if (n >= 8)
    {
        float lo = 1e9f, hi = -1e9f;
        double path = 0;
        for (int i = 0; i < n; ++i)
        {
            const float f = t.histAt (i).logF;
            lo = std::min (lo, f);
            hi = std::max (hi, f);
            if (i)
                path += std::abs (f - t.histAt (i - 1).logF);
        }
        const double range = (hi - lo) * 1200, ratio = path * 1200 / std::max (range, 1.0);
        m = smoothstep (range, 40, 90) * (1 - smoothstep (ratio, 2.5, 4.5));
    }
    t.motion += (m - t.motion) * onePole (dt, m > t.motion ? 0.06 : 0.6);
}
}
