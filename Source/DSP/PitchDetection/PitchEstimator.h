#pragma once
#include "../ResonanceDetection/PeakExtractor.h"
#include "../SpectralAnalyzer/SpectralAnalyzer.h"

namespace rh
{
struct Pitch
{
    double hz = 0;
    double confidence = 0;
    int harmonics = 0;
    int age = 0;
};

struct PitchSet
{
    std::array<Pitch, kMaxPitches> p{};
    int count = 0;
    double periodicity = 0;
    double periodicHz = 0;
};

/** ENGINE 04 (estimation part). Two complementary estimators:
    1. iterative harmonic-comb matching on extracted peaks (polyphonic, up to six pitches);
    2. normalised autocorrelation (NSDF) of the waveform, which confirms the dominant pitch.
    Candidates must survive several frames before they are reported. */
class PitchEstimator
{
public:
    void prepare (double analysisRate);
    void reset ();
    void process (const PeakList& peaks, const SpectralAnalyzer& waveform, double dt, bool lock) noexcept;

    const PitchSet& result () const { return out; }

private:
    void autocorrelate (const SpectralAnalyzer&) noexcept;
    double fs = 48000;
    RealFFT fft;
    std::vector<double> x, re, im, ac;
    double acHz = 0, acClarity = 0;
    std::array<Pitch, kMaxPitches * 2> tracked{};
    PitchSet out;
};
}
