#pragma once
#include "../SpectralAnalyzer/SpectralAnalyzer.h"

namespace rh
{
struct Peak
{
    double freq = 0, binHz = 0, lag = 0, window = 0;
    float db = kSilenceDb, prominence = 0, contrast = 0, snr = 0, excess = 0, context = kSilenceDb, q = 1, slowDb = kSilenceDb;
};

struct PeakList
{
    std::array<Peak, kMaxPeaks> p{};
    int count = 0;
};

/** Extracts interpolated peaks, taking each frequency region from the resolution best suited to it,
    and measures spectral prominence, local contrast, width and excess over the surrounding peaks. */
class PeakExtractor
{
public:
    static void extract (const SpectrumSet&, Quality, double lowHz, double highHz, PeakList&) noexcept;

    /** Upper limits (Hz) of the regions served by FFT 16384 and FFT 8192. */
    static std::array<double, 2> regionLimits (Quality q)
    {
        return q == Quality::HighPrecision ? std::array{ 700.0, 10000.0 } : std::array{ 120.0, 1000.0 };
    }

private:
    /** Resonances excited by broadband sound (bow, breath, room noise) are wider than an FFT bin and
        break up into many flickering peaks. They are found in the slow, 1/36-octave smoothed spectrum
        and replace the short-term peaks inside their band when its energy is not tonal. */
    static void extractBroad (const SpectrumSet&, Quality, double lowHz, double highHz, PeakList&) noexcept;
};
}
