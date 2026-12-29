#pragma once
// Plain data shared by all DSP modules. No JUCE dependency anywhere below Source/DSP.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace rh
{
inline constexpr int kMaxFilters = 32;
inline constexpr int kMaxTracks = 64;
inline constexpr int kMaxPeaks = 128;
inline constexpr int kMaxPitches = 6;
inline constexpr int kNumRes = 3; // FFT 2048 / 8192 / 16384
inline constexpr int kDisplayPoints = 512;
inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kMinFreq = 20.0;
inline constexpr double kMaxFreq = 20000.0;
inline constexpr float kSilenceDb = -140.0f;

enum class OperatingMode : int
{
    Automatic,
    Manual,
    Hybrid
};
enum class Quality : int
{
    LowLatency,
    HighPrecision
};
enum class FilterMode : int
{
    Static,
    Dynamic,
    Tracking
};
enum class ChannelTarget : int
{
    Both,
    First,
    Second
}; // First = L or Mid, Second = R or Side
enum class StereoMode : int
{
    Linked,
    DualMono,
    MidSide,
    Adaptive
};
enum class MonitorMode : int
{
    Processed,
    Removed,
    Difference,
    Input,
    Output
};
enum class WindowType : int
{
    Hann,
    BlackmanHarris
};
enum class ResonanceClass : int
{
    Static,
    Dynamic,
    Moving,
    Transient
};

struct FilterSettings
{
    bool on = false, bypass = false, tracking = false, locked = false;
    double freq = 1000.0, q = 8.0, reduction = 6.0;
    double attackMs = 10.0, releaseMs = 120.0, threshold = -30.0;
    FilterMode mode = FilterMode::Static;
    ChannelTarget channel = ChannelTarget::Both;
};

/** Complete user-facing control state. Percent parameters are normalised to 0..1. */
struct EngineParams
{
    double inputGainDb = 0, outputGainDb = 0, mix = 1;
    bool bypass = false, dcBlock = true;
    OperatingMode mode = OperatingMode::Automatic;
    Quality quality = Quality::HighPrecision;
    WindowType window = WindowType::Hann;

    double sensitivity = 0.5, confidenceThreshold = 0.6;
    int maxResonances = 12;
    double maxReductionDb = 9, minPersistenceMs = 200, detectLowHz = 30, detectHighHz = 16000;
    double trackingSpeed = 0.5, trackingRangeSemitones = 4;
    double autoAttackMs = 15, autoReleaseMs = 150;

    double fundamentalProtection = 0.8, harmonicProtection = 0.7;
    bool pitchLock = false;

    double transparency = 0.5, budgetDb = 48, transientProtection = 0.5;
    bool loudnessComp = false;

    StereoMode stereoMode = StereoMode::Linked;
    double link = 0.5;
    bool correlationProtection = true;

    MonitorMode monitor = MonitorMode::Processed;
    double deltaGainDb = 0;

    bool priority = true, masking = true, multiInstance = false, useMemory = true;
    double learnSeconds = 45;

    std::array<FilterSettings, kMaxFilters> filters{};
};

inline double dbToGain (double db)
{
    return std::pow (10.0, db * 0.05);
}

inline double gainToDb (double g)
{
    return g > 1e-7 ? 20.0 * std::log10 (g) : -140.0;
}

inline float powToDb (double p)
{
    return p > 1e-14 ? (float)(10.0 * std::log10 (p)) : kSilenceDb;
}

inline double centsBetween (double a, double b)
{
    return 1200.0 * std::log2 (a / b);
}

inline double smoothstep (double x, double lo, double hi)
{
    const double t = std::clamp ((x - lo) / (hi - lo), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

inline double lerp (double a, double b, double t)
{
    return a + (b - a) * t;
}

/** One-pole coefficient: fraction of the remaining distance covered in dt for time constant tau. */
inline double onePole (double dt, double tau)
{
    return tau <= 0 ? 1.0 : 1.0 - std::exp (-dt / tau);
}

/** Nearest MIDI note, or -1 when out of range. */
inline int noteFor (double hz)
{
    if (hz < 8.0)
        return -1;
    const int n = (int)std::lround (69.0 + 12.0 * std::log2 (hz / 440.0));
    return n >= 0 && n < 128 ? n : -1;
}

inline double noteHz (int n)
{
    return 440.0 * std::pow (2.0, (n - 69) / 12.0);
}
}
