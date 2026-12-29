#include "AnalysisEngine.h"

namespace rh
{
void AnalysisEngine::prepare (double sr, int channels)
{
    fs = sr;
    numCh = channels;
    decim = sr > 150000 ? 4 : sr > 70000 ? 2 : 1;
    rate = fs / decim;
    for (auto& d : decimators)
        d.prepare (decim, fs);
    for (auto& v : raw)
        v.assign ((size_t)(kHopHigh * decim), 0.0f);
    for (auto& v : dec)
        v.assign (kHopHigh, 0.0f);
    for (auto& a : analyzers)
        a.prepare (rate);
    for (auto& d : detectors)
    {
        SpectralAnalyzer::prepareSet (d.set, rate);
        d.pitch.prepare (rate);
        d.masking.prepare (d.set[1]);
    }
    for (auto& v : dispPower)
        v.assign (8193, 0.0);
    window = WindowType::Hann;
    reset();
}

void AnalysisEngine::reset()
{
    for (auto& a : analyzers)
        a.reset();
    for (auto& d : detectors)
    {
        SpectralAnalyzer::prepareSet (d.set, rate);
        d.pitch.reset();
        d.tracker.reset();
    }
    for (auto& v : dispPower)
        std::fill (v.begin(), v.end(), 0.0);
    assigned = {};
    hold.fill (kSilenceDb);
    targets.writeSlot() = {};
    targets.publish();
}

int AnalysisEngine::pump (Fifo& fifo, const EngineParams& p)
{
    int done = 0;
    for (;;)
    {
        const int hop = p.quality == Quality::LowLatency ? kHopLow : kHopHigh, need = hop * decim;
        if (fifo.available() < (size_t)need)
            return done;
        float* ptr[4]{ raw[0].data(), raw[1].data(), raw[2].data(), raw[3].data() };
        fifo.pop (ptr, need);
        for (size_t c = 0; c < 4; ++c)
        {
            if (numCh == 1 && (c & 1))
                continue;
            decimators[c].process (raw[c].data(), dec[c].data(), need);
            analyzers[c].push (dec[c].data(), hop);
        }
        if (p.window != window)
        {
            window = p.window;
            for (auto& a : analyzers)
                a.setWindow (window);
        }
        frame (p, hop / rate);
        ++done;
    }
}

void AnalysisEngine::frame (const EngineParams& p, double dt)
{
    const int numDet = numCh == 2 && p.stereoMode != StereoMode::Linked ? 2 : 1;
    if (numDet != lastDet || p.stereoMode != lastStereo)
    {
        lastDet = numDet;
        lastStereo = p.stereoMode;
        reset();
        return;
    }

    const int res = std::clamp (displayRes.load (std::memory_order_relaxed), 0, 2);
    for (size_t c = 0; c < (size_t)numCh; ++c)
    {
        analyzers[c].transform (7);
        analyzers[c + 2].transform (1 << res);
    }

    for (int di = 0; di < numDet; ++di)
    {
        auto& d = detectors[(size_t)di];
        const auto* second = numDet == 1 && numCh == 2 ? &analyzers[1] : nullptr;
        SpectralAnalyzer::accumulate (d.set, analyzers[(size_t)di], second, dt, p.quality, window);
        PeakExtractor::extract (d.set, p.quality, 25.0, std::min (18000.0, rate * 0.45), d.peaks);
        d.pitch.process (d.peaks, analyzers[(size_t)di], dt, p.pitchLock);

        // The detection range limits which peaks may become resonances, not what the pitch estimator hears.
        PeakList inRange;
        inRange.count = 0;
        for (int i = 0; i < d.peaks.count; ++i)
            if (const auto& k = d.peaks.p[(size_t)i]; k.freq >= p.detectLowHz && k.freq <= p.detectHighHz)
                inRange.p[(size_t)inRange.count++] = k;
        d.tracker.process (inRange, d.pitch.result(), d.set, p, dt);

        if (p.masking)
            d.masking.update (d.set[1]);
        for (auto& t : d.tracker.tracks)
        {
            if (t.id == 0)
                continue;
            const double f = t.freq();
            if (p.masking && t.live)
                t.maskingMargin = d.masking.margin (d.set[1], f, t.level);
            t.shared = p.multiInstance ? InstanceHub::get().countOthers (hubSlot, f) : 0;
            const auto hint = memory.lookup (f);
            ResonanceClassifier::classify (t, p, p.useMemory && hint.approved ? 0.15 : 0.0);
            if (hint.ignored)
            {
                t.confidence = 0;
                t.importance = 0;
                t.suggestedReduction = 0;
            }
        }
    }

    const auto& pt = detectors[0].pitch.result();
    const double hz = pt.count > 0 && pt.p[0].confidence > 0.6 ? pt.p[0].hz : 0;
    memory.observe (detectors[0].tracker.tracks, hz, p.confidenceThreshold * 0.85, dt);
    if (numDet == 2)
        memory.observe (detectors[1].tracker.tracks, hz, p.confidenceThreshold * 0.85, dt, false);

    allocate (p, numDet);
    publish (p, numDet, dt);
}

void AnalysisEngine::allocate (const EngineParams& p, int numDet)
{
    auto find = [this] (const Assignment& a) -> Track*
    {
        for (auto& t : detectors[(size_t)a.det].tracker.tracks)
            if (t.id == a.id && t.id)
                return &t;
        return nullptr;
    };

    int active = 0;
    for (size_t i = 0; i < kMaxFilters; ++i) // keep existing assignments with hysteresis
    {
        auto& a = assigned[i];
        if (a.id == 0)
            continue;
        const auto* t = a.det < numDet ? find (a) : nullptr;
        if (p.filters[i].on || t == nullptr || p.mode != OperatingMode::Automatic || t->confidence < p.confidenceThreshold - 0.15 ||
            (! t->live && t->gap > 0.5))
            a = {};
        else
            ++active;
    }

    struct Cand
    {
        Track* t;
        int det;
    };

    std::array<Cand, kMaxTracks * 2> cand;
    int n = 0;
    if (p.mode == OperatingMode::Automatic)
        for (int d = 0; d < numDet; ++d)
            for (auto& t : detectors[(size_t)d].tracker.tracks)
            {
                if (t.id == 0 || ! t.live || t.cls == ResonanceClass::Transient || t.confidence < p.confidenceThreshold ||
                    t.suggestedReduction < 0.5)
                    continue;
                bool have = false;
                for (auto& a : assigned)
                    have = have || (a.id == t.id && a.det == d);
                if (! have)
                    cand[(size_t)n++] = { &t, d };
            }
    std::sort (cand.begin(), cand.begin() + n, [] (const Cand& a, const Cand& b) { return a.t->importance > b.t->importance; });

    for (int c = 0; c < n; ++c)
    {
        int slot = -1;
        if (active < p.maxResonances)
            for (int i = 0; i < kMaxFilters && slot < 0; ++i)
                if (! p.filters[(size_t)i].on && assigned[(size_t)i].id == 0)
                    slot = i;
        if (slot < 0 && active > 0) // full: replace only a clearly less important one
        {
            double low = cand[(size_t)c].t->importance * 0.6;
            for (int i = 0; i < kMaxFilters; ++i)
                if (assigned[(size_t)i].id)
                    if (const auto* t = find (assigned[(size_t)i]); t && t->importance < low)
                    {
                        low = t->importance;
                        slot = i;
                    }
            if (slot >= 0)
                --active;
        }
        if (slot < 0)
            break;
        assigned[(size_t)slot] = { cand[(size_t)c].t->id, cand[(size_t)c].det };
        ++active;
    }
    while (active > p.maxResonances) // the user lowered the limit
    {
        int worst = -1;
        double low = 1e9;
        for (int i = 0; i < kMaxFilters; ++i)
            if (assigned[(size_t)i].id)
                if (auto* t = find (assigned[(size_t)i]); t && t->importance < low)
                {
                    low = t->importance;
                    worst = i;
                }
        if (worst < 0)
            break;
        assigned[(size_t)worst] = {};
        --active;
    }

    auto& out = targets.writeSlot();
    int published = 0;
    for (size_t i = 0; i < kMaxFilters; ++i)
    {
        auto& s = out[i];
        s = {};
        if (const auto& a = assigned[i]; a.id)
        {
            const auto* t = find (a);
            s.source = t->id * 2 + (uint32_t)a.det;
            s.freq = t->freq();
            s.q = t->suggestedQ;
            s.reduction = std::min (t->suggestedReduction, p.maxReductionDb);
            s.threshold = t->suggestedThreshold;
            s.channel = numDet == 1 ? ChannelTarget::Both : a.det == 0 ? ChannelTarget::First : ChannelTarget::Second;
            if (numDet == 2 && p.stereoMode != StereoMode::MidSide) // same resonance on both sides: treat it as one
                for (auto& o : detectors[(size_t)(1 - a.det)].tracker.tracks)
                    if (o.id && o.live && o.confidence > p.confidenceThreshold * 0.8 && std::abs (centsBetween (o.freq(), s.freq)) < 25)
                    {
                        s.channel = ChannelTarget::Both;
                        break;
                    }
            if (p.multiInstance && published < InstanceHub::kPerSlot)
                InstanceHub::get().publish (hubSlot, published++, (float)s.freq);
        }
        if (const auto& u = p.filters[i]; u.on && ! u.locked && (u.tracking || u.mode == FilterMode::Tracking))
        {
            // Follow the strongest confirmed track inside the tracking range of the user's own setting.
            double best = 0;
            for (int d = 0; d < numDet; ++d)
                for (auto& t : detectors[(size_t)d].tracker.tracks)
                {
                    if (t.id == 0 || ! t.live || t.cls == ResonanceClass::Transient)
                        continue;
                    const double dist = std::abs (centsBetween (t.freq(), u.freq)) / (100 * p.trackingRangeSemitones);
                    if (dist > 1)
                        continue;
                    const double score = std::max (1.0, t.prominence) * (1 - 0.5 * dist);
                    if (score > best)
                    {
                        best = score;
                        s.followFreq = t.freq();
                    }
                }
        }
    }
    while (published < InstanceHub::kPerSlot)
        InstanceHub::get().publish (hubSlot, published++, 0);
    targets.publish();
}

void AnalysisEngine::publish (const EngineParams& p, int numDet, double dt)
{
    auto& s = snapshots.writeSlot();
    const int res = std::clamp (displayRes.load (std::memory_order_relaxed), 0, 2);
    const bool lin = linearAxis.load (std::memory_order_relaxed), clearHold = resetHold.exchange (false) || lin != s.linearAxis;
    const double c = onePole (dt, 0.08), bin = rate / kFftSizes[(size_t)res];
    const int bins = kFftSizes[(size_t)res] / 2;
    for (size_t io = 0; io < 2; ++io)
        for (int k = 0; k <= bins; ++k)
        {
            double v = analyzers[io * 2].instantPower (res)[(size_t)k];
            if (numCh == 2)
                v = std::max (v, analyzers[io * 2 + 1].instantPower (res)[(size_t)k]);
            dispPower[io][(size_t)k] += (v - dispPower[io][(size_t)k]) * c;
        }

    if (clearHold)
        hold.fill (kSilenceDb);
    for (int i = 0; i < kDisplayPoints; ++i)
    {
        const auto n = (size_t)i;
        const double f = AnalysisSnapshot::pointHz (i, lin), f0 = AnalysisSnapshot::pointHz (std::max (0, i - 1), lin),
                     f1 = AnalysisSnapshot::pointHz (std::min (kDisplayPoints - 1, i + 1), lin);
        const double lo = 0.5 * (f0 + f) / bin, hi = 0.5 * (f + f1) / bin;
        for (size_t io = 0; io < 2; ++io)
        {
            const auto& d = dispPower[io];
            double v;
            if (hi - lo > 1.5)
            {
                v = 0;
                for (int k = (int)std::ceil (lo); k <= std::min (bins, (int)hi); ++k)
                    v = std::max (v, d[(size_t)k]);
            }
            else
            {
                const double x = std::min (f / bin, bins - 1.0);
                const auto k = (size_t)x;
                v = lerp (d[k], d[k + 1], x - (double)k);
            }
            (io == 0 ? s.input : s.output)[n] = powToDb (v);
        }
        hold[n] = std::max (hold[n] - (float)(dt * 1.5), s.input[n]);
        s.baseline[n] = Spectrum::grid (detectors[0].set[(size_t)res].baselineDb, f);
        s.noise[n] = Spectrum::grid (detectors[0].set[(size_t)res].noiseDb, f);
    }
    s.peakHold = hold;
    s.linearAxis = lin;
    s.pitches = detectors[0].pitch.result();
    s.frame = ++frames;

    s.count = 0;
    for (int d = 0; d < numDet; ++d)
        for (auto& t : detectors[(size_t)d].tracker.tracks)
        {
            if (t.id == 0 || ! t.live || t.confidence < 0.2 || s.count >= kMaxTracks)
                continue;
            auto& r = s.resonances[(size_t)s.count++];
            r = {};
            r.id = t.id * 2 + (uint32_t)d;
            r.freq = (float)t.freq();
            r.db = (float)t.level;
            r.q = (float)t.q;
            r.confidence = (float)t.confidence;
            r.persistence = (float)t.totalTime;
            r.reduction = (float)std::min (t.suggestedReduction, p.maxReductionDb);
            r.suggestedQ = (float)t.suggestedQ;
            r.threshold = (float)t.suggestedThreshold;
            r.harmonicity = (float)t.harmonicity;
            r.harmonic = t.harmonic;
            r.importance = (float)t.importance;
            r.cls = t.cls;
            r.channel = numDet == 1 ? 0 : d + 1;
            r.shared = t.shared;
            r.occurrences = t.occurrences;
            r.note = t.harmonicity > 0.5 ? noteFor (t.pitchHz) : -1;
            r.approved = memory.lookup (t.freq()).approved;
            for (int i = 0; i < kMaxFilters; ++i)
                if (assigned[(size_t)i].id == t.id && assigned[(size_t)i].det == d)
                    r.slot = i;
        }
    std::sort (s.resonances.begin(), s.resonances.begin() + s.count, [] (auto& a, auto& b) { return a.confidence > b.confidence; });
    snapshots.publish();
}
}
