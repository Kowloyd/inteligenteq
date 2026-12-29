#pragma once
#include "../HarmonicAnalysis/HarmonicAnalyzer.h"
#include "Track.h"

namespace rh
{
/** ENGINE 05: associates peaks over time with an alpha-beta filter in log-frequency.
    - peak association: globally cheapest pair first, gated by resolution and maximum velocity
    - lost-track recovery: short gaps coast along the trajectory; dormant tracks can be re-acquired
      for four seconds, which is how repeated occurrences are counted
    - latency compensation: moving tracks are extrapolated over the FFT window delay */
class ResonanceTracker
{
public:
    void reset () { tracks = {}; }

    void process (const PeakList&, const PitchSet&, const SpectrumSet&, const EngineParams&, double dt) noexcept;

    std::array<Track, kMaxTracks> tracks{};

    static double maxVelocity (double speed) { return 0.25 * std::pow (24.0, std::clamp (speed, 0.0, 1.0)); } // 0.25..6 oct/s

private:
    void hit (Track&, const Peak&, const PitchSet&, const SpectrumSet&, const EngineParams&, double dt) noexcept;
    void miss (Track&, double dt) noexcept;
    static void updateMotion (Track&, double dt) noexcept;
    uint32_t nextId = 1;
    static inline constexpr double kCoast = 0.15, kDormant = 4.0;
};
}
