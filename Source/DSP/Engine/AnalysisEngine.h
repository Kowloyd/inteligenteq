#pragma once
#include "../../Core/Communication/InstanceHub.h"
#include "../../Core/Threading/LockFree.h"
#include "../AdaptiveFilters/AdaptiveFilterBank.h"
#include "../FFT/Decimator.h"
#include "../ResonanceClassification/ResonanceClassifier.h"
#include "../ResonanceMemory/ResonanceMemory.h"
#include "../ResonanceTracking/ResonanceTracker.h"

namespace rh
{
/** One detected resonance as presented to the user interface. */
struct ResonanceInfo
{
    uint32_t id = 0;
    float freq = 0, db = kSilenceDb, q = 1, confidence = 0, persistence = 0, reduction = 0, suggestedQ = 8, threshold = -30,
          harmonicity = 0, importance = 0;
    ResonanceClass cls = ResonanceClass::Transient;
    int channel = 0, slot = -1, harmonic = 0, shared = 0, occurrences = 1, note = -1;
    bool approved = false;
};

/** Consistent picture of one analysis frame. Display arrays hold kDisplayPoints values from
    20 Hz to 20 kHz on the axis selected with setLinearAxis(). */
struct AnalysisSnapshot
{
    std::array<float, kDisplayPoints> input{}, output{}, peakHold{}, baseline{}, noise{};
    std::array<ResonanceInfo, kMaxTracks> resonances{};
    int count = 0;
    PitchSet pitches;
    bool linearAxis = false;
    uint32_t frame = 0;

    static double pointHz (int i, bool linear)
    {
        const double t = (double)i / (kDisplayPoints - 1);
        return linear ? kMinFreq + t * (kMaxFreq - kMinFreq) : kMinFreq * std::pow (kMaxFreq / kMinFreq, t);
    }
};

/** Everything that happens off the audio thread. pump() is called by exactly one thread at a time. */
class AnalysisEngine
{
public:
    using Fifo = FrameFifo<4>; // processing channels 0/1 before the filters, then after them

    AnalysisEngine() : hubSlot (InstanceHub::get().acquire()) {}

    ~AnalysisEngine() { InstanceHub::get().release (hubSlot); }

    void prepare (double sampleRate, int channels);
    void reset ();
    /** Consumes all complete hops in the FIFO; returns the number of analysis frames computed. */
    int pump (Fifo&, const EngineParams&);

    TripleBuffer<SlotTargets> targets;        // -> audio thread
    TripleBuffer<AnalysisSnapshot> snapshots; // -> GUI thread
    ResonanceMemory memory;

    // display options, set by the GUI
    std::atomic<bool> linearAxis{ false }, resetHold{ false };
    std::atomic<int> displayRes{ 1 };

    const std::array<Track, kMaxTracks>& tracks (int det) const { return detectors[(size_t)det].tracker.tracks; }

    static constexpr int kHopLow = 512, kHopHigh = 1024;

private:
    struct Detector
    {
        SpectrumSet set;
        PeakList peaks;
        PitchEstimator pitch;
        ResonanceTracker tracker;
        MaskingModel masking;
    };

    void frame (const EngineParams&, double dt);
    void allocate (const EngineParams&, int numDet);
    void publish (const EngineParams&, int numDet, double dt);

    double fs = 48000, rate = 48000;
    int decim = 1, numCh = 2;
    std::array<Decimator, 4> decimators;
    std::array<std::vector<float>, 4> raw, dec;
    std::array<SpectralAnalyzer, 4> analyzers;
    std::array<Detector, 2> detectors;
    std::array<std::vector<double>, 2> dispPower;
    std::array<float, kDisplayPoints> hold{};

    struct Assignment
    {
        uint32_t id = 0;
        int det = 0;
    };

    std::array<Assignment, kMaxFilters> assigned{};
    WindowType window = WindowType::Hann;
    int lastDet = 0;
    StereoMode lastStereo = StereoMode::Linked;
    int hubSlot = -1;
    uint32_t frames = 0;
};
}
