#pragma once
#include "DSP/Common/Types.h"
#include <juce_audio_processors/juce_audio_processors.h>

/** Parameter IDs are part of saved sessions and host automation: never rename them. */
namespace pid
{
#define RH_ID(n) inline constexpr const char* n = #n
RH_ID (inputGain);
RH_ID (outputGain);
RH_ID (mix);
RH_ID (bypass);
RH_ID (dcBlock);
RH_ID (mode);
RH_ID (quality);
RH_ID (window);
RH_ID (sensitivity);
RH_ID (confidence);
RH_ID (maxResonances);
RH_ID (maxReduction);
RH_ID (minPersistence);
RH_ID (detectLow);
RH_ID (detectHigh);
RH_ID (trackingSpeed);
RH_ID (trackingRange);
RH_ID (autoAttack);
RH_ID (autoRelease);
RH_ID (fundamentalProtection);
RH_ID (harmonicProtection);
RH_ID (pitchLock);
RH_ID (transparency);
RH_ID (budget);
RH_ID (transientProtection);
RH_ID (loudnessComp);
RH_ID (stereoMode);
RH_ID (channelLink);
RH_ID (correlationProtection);
RH_ID (monitor);
RH_ID (deltaGain);
RH_ID (priority);
RH_ID (masking);
RH_ID (multiInstance);
RH_ID (useMemory);
RH_ID (learnTime);
#undef RH_ID
}

/** Fields of each of the 32 filters. The full ID is "f01_freq" ... "f32_channel". */
enum class FilterField
{
    On,
    Bypass,
    Lock,
    Freq,
    Q,
    Reduction,
    Attack,
    Release,
    Threshold,
    Mode,
    Tracking,
    Channel,
    Count
};

/** Owns the parameter layout and gives every thread a lock-free view of it as rh::EngineParams. */
class ParameterManager
{
public:
    explicit ParameterManager (juce::AudioProcessorValueTreeState&);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout ();
    static juce::String filterId (int index, FilterField);

    /** Reads only atomics: safe on the audio, analysis and message threads. */
    void read (rh::EngineParams&) const noexcept;

    // Message-thread helpers that notify the host correctly
    juce::RangedAudioParameter& param (const juce::String& id) const { return *state.getParameter (id); }

    float value (const juce::String& id) const { return state.getRawParameterValue (id)->load(); }

    void set (const juce::String& id, float realValue, bool gesture = true) const;

    void setFilter (int index, FilterField f, float v, bool gesture = true) const { set (filterId (index, f), v, gesture); }

    float filterValue (int index, FilterField f) const { return filters[(size_t)index][(size_t)f]->load (std::memory_order_relaxed); }

    /** First slot without a user filter, or -1. */
    int freeSlot () const;
    /** Creates a user filter; returns the slot or -1 when all 32 are taken. */
    int createFilter (double freq, double q, double reduction, rh::FilterMode, double threshold, int channel = 0) const;
    /** Returns false (and does nothing) for locked filters. */
    bool removeFilter (int index) const;

    juce::AudioProcessorValueTreeState& state;

private:
    using Raw = std::atomic<float>*;
    std::array<std::array<Raw, (size_t)FilterField::Count>, rh::kMaxFilters> filters{};
    Raw r[40]{};
};
