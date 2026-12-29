#include "ResonanceClassifier.h"

namespace rh
{
void ResonanceClassifier::classify (Track& t, const EngineParams& p, double memoryBonus) noexcept
{
    // A burst stays inside an FFT window for the window's whole length, so that time is not persistence.
    const double need = p.minPersistenceMs * 0.001 + t.window * 0.9;
    // A burst leaving the analysis window, or the inaudible tail of one.
    const bool fading = (t.runLength < 1.6 * need && t.level < t.levelMax - 12) || (t.runLength < 3 && t.level < t.levelMax - 25);
    const bool persistent = (t.runLength >= need && ! fading) || (t.occurrences >= 3 && t.totalTime >= 2 * need);
    const double levelStd = std::sqrt (std::max (0.0, t.levelVar));

    if (! persistent)
        t.cls = ResonanceClass::Transient;
    else if (t.motion > (t.cls == ResonanceClass::Moving ? 0.25 : 0.5))
        t.cls = ResonanceClass::Moving;
    else
    {
        const double limit = t.cls == ResonanceClass::Dynamic ? 1.8 : 2.5;
        t.cls = levelStd > limit || (t.occurrences >= 3 && t.runLength < 3.0) ? ResonanceClass::Dynamic : ResonanceClass::Static;
    }

    // --- musical protection ------------------------------------------------------------------
    // A partial is judged against its own series, not against the general spectrum. If the same
    // frequency keeps standing out under several different notes it belongs to the body or room.
    const double diversity = smoothstep (t.noteDiversity(), 2, 5);
    const double prot =
        (t.harmonic == 1 ? p.fundamentalProtection : p.harmonicProtection) * smoothstep (t.harmonicity, 0.25, 0.7) * (1 - 0.6 * diversity);
    const double allowance = t.harmonic == 1 ? 12.0 : 8.0;
    const double excess = lerp (t.excess, std::min (t.excess, t.seriesExcess - allowance), prot);

    // --- confidence --------------------------------------------------------------------------
    const double lo = 11.0 - 8.0 * p.sensitivity; // 11 dB .. 3 dB
    const double e = smoothstep (excess, lo, lo + 9);
    const double persist = 1 - std::exp (-t.totalTime / (1.2 * need));
    const double stable =
        t.cls == ResonanceClass::Moving ? std::exp (-std::pow (t.jitterCents / 80, 2)) : std::exp (-std::pow (t.jitterCents / 25, 2));
    const double snr = smoothstep (t.snr, 8, 24), narrow = smoothstep (t.q, 1.5, 5);
    const double contrast = smoothstep (t.contrast, 3, 12);
    const double repeat = std::min (0.12, 0.04 * (t.occurrences - 1));
    double c = 0.40 * e + 0.22 * persist + 0.16 * stable + 0.10 * snr + 0.12 * contrast + repeat + memoryBonus;
    c *= smoothstep (excess, lo - 4, lo + 2) * (0.4 + 0.6 * narrow);
    if (t.cls == ResonanceClass::Transient)
        c *= 0.4;
    t.confidence = std::clamp (c, 0.0, 1.0);

    // --- suggestion --------------------------------------------------------------------------
    const double keep = 1.0 + 4.0 * p.transparency; // dB deliberately left standing
    double red = std::max (0.0, excess - keep) * (1.0 - 0.35 * p.transparency);
    if (t.harmonic == 1)
        red *= 1 - prot; // 100 % = fundamentals untouchable
    if (t.shared > 0)
        red *= 0.6; // another instance is already on it
    t.suggestedReduction = std::clamp (red, 0.0, 18.0);
    t.suggestedQ = std::clamp (t.q * lerp (0.6, 0.9, p.transparency), 3.0, 30.0);
    if (t.cls == ResonanceClass::Moving)
        t.suggestedQ = std::min (t.suggestedQ, 10.0);
    t.suggestedThreshold = std::clamp (t.level - excess + keep, -90.0, 0.0);

    const double audible = p.masking ? smoothstep (t.maskingMargin, 0, 18) : 1.0;
    t.importance =
        t.confidence * (0.3 + 0.7 * audible) * (p.priority ? std::max (0.0, excess) * (1 + smoothstep (t.level, -80, -20)) : 1.0);
    if (p.masking)
        t.confidence *= 0.6 + 0.4 * audible;
}
}
