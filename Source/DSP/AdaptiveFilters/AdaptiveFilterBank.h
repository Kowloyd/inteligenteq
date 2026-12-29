#pragma once
#include "../StereoEngine/StereoEngine.h"
#include "../TransparencyEngine/TransparencyEngine.h"
#include "Svf.h"

namespace rh
{
/** What the analysis thread asks of one automatic filter, plus the followed frequency of user filters. */
struct SlotTarget
{
    uint32_t source = 0; // track id; 0 = no automatic use
    double freq = 1000, q = 8, reduction = 0, threshold = -30;
    ChannelTarget channel = ChannelTarget::Both;
    double followFreq = 0; // > 0: tracked centre frequency for a user filter in this slot
};

using SlotTargets = std::array<SlotTarget, kMaxFilters>;

/** ENGINE 06: 32 independent notch/bell filters in series, all state preallocated.
    Control values are updated on a fixed sample grid (about every 1/3 ms) that does not depend on
    the host block size; coefficients are interpolated per sample in between. */
class AdaptiveFilterBank
{
public:
    void prepare (double sampleRate, int channels);
    void reset ();

    int controlInterval () const { return ctl; }

    /** Processes one segment that never crosses a control boundary; boundary=true when it starts on one. */
    void controlUpdate (const EngineParams&, const SlotTargets&, TransparencyEngine&, const StereoEngine&, int numCh) noexcept;
    void process (double* const* ch, int numCh, int n) noexcept;

    struct Meter
    {
        std::atomic<float> freq{ 0 }, q{ 1 }, red{ 0 }, red2{ 0 };
        std::atomic<int> owner{ 0 };
    }; // owner: 0 off, 1 auto, 2 user

    std::array<Meter, kMaxFilters> meters;
    std::atomic<float> totalReduction{ 0 };

private:
    struct Channel
    {
        Svf bell, det;
        double power = 0, red = 0;
        BellCoefs c, step; // current value and per-sample increment
    };

    struct Slot
    {
        std::array<Channel, 2> ch;
        uint32_t key = 0; // identity of the current user; a change forces fade-out first
        bool sounding = false, dynamic = false, moving = false;
        double logF = 10, q = 8, detG = 0.1, detK = 0.1;
        double lastG = -1, lastLogF = -1;
    };

    std::array<Slot, kMaxFilters> slots;
    double fs = 48000, dt = 0;
    int ctl = 16, counter = 0;
};
}
