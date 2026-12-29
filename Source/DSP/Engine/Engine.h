#pragma once
#include "../DeltaMonitoring/DeltaMonitor.h"
#include "../InputConditioning/InputConditioner.h"
#include "AnalysisEngine.h"
#include <functional>
#include <thread>

namespace rh
{
/** Complete processor without any plugin framework.
    Threads: process() = audio, analysis = own std::thread (or inside process() when synchronous),
    everything else = message thread. The audio path has zero latency. */
class Engine
{
public:
    using ParamSource = std::function<void (EngineParams&)>;

    ~Engine() { stop(); }

    /** Allocates everything. source is read by the analysis thread and must be thread safe.
        synchronous = analyse inside process(): deterministic, for offline rendering and tests only. */
    void prepare (double sampleRate, int maxBlock, int channels, ParamSource source, bool synchronous);
    void reset ();
    void stop ();
    void process (double* const* ch, int numCh, int numSamples, const EngineParams&) noexcept;

    static constexpr int latencySamples () { return 0; }

    AnalysisEngine analysis;
    AdaptiveFilterBank filters;
    StereoEngine stereo;
    std::array<LevelMeter, 2> inMeter, outMeter;
    std::atomic<float> audioLoad{ 0 }, analysisLoad{ 0 }, makeupDb{ 0 };

    unsigned droppedFrames () const { return fifo.droppedFrames(); }

private:
    void processChunk (double* const* ch, int numCh, int n, const EngineParams&) noexcept;
    void run ();

    double fs = 48000;
    int maxN = 512, numChannels = 2;
    bool sync = false;
    AnalysisEngine::Fifo fifo;
    InputConditioner conditioner;
    DeltaMonitor monitor;
    TransparencyEngine transparency;
    LoudnessCompensator loudness;
    std::array<std::vector<double>, 2> raw, dry, pre, wet;
    int ctlPos = 0;
    double segIn = 0, segOut = 0, segL = 0, segR = 0, segX = 0;
    int segN = 0;
    double makeup = 1, mix = 1, outGain = 1, bypassMix = 0, wetFade = 1, smooth = 0;
    bool first = true;
    StereoMode activeStereo = StereoMode::Linked;
    ParamSource source;
    EngineParams analysisParams;
    std::thread worker;
    std::atomic<bool> running{ false };
};
}
