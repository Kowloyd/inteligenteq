#include "ParameterManager.h"

using APVTS = juce::AudioProcessorValueTreeState;
using Range = juce::NormalisableRange<float>;

static const char* const kGlobals[]{ pid::inputGain,
                                     pid::outputGain,
                                     pid::mix,
                                     pid::bypass,
                                     pid::dcBlock,
                                     pid::mode,
                                     pid::quality,
                                     pid::window,
                                     pid::sensitivity,
                                     pid::confidence,
                                     pid::maxResonances,
                                     pid::maxReduction,
                                     pid::minPersistence,
                                     pid::detectLow,
                                     pid::detectHigh,
                                     pid::trackingSpeed,
                                     pid::trackingRange,
                                     pid::autoAttack,
                                     pid::autoRelease,
                                     pid::fundamentalProtection,
                                     pid::harmonicProtection,
                                     pid::pitchLock,
                                     pid::transparency,
                                     pid::budget,
                                     pid::transientProtection,
                                     pid::loudnessComp,
                                     pid::stereoMode,
                                     pid::channelLink,
                                     pid::correlationProtection,
                                     pid::monitor,
                                     pid::deltaGain,
                                     pid::priority,
                                     pid::masking,
                                     pid::multiInstance,
                                     pid::useMemory,
                                     pid::learnTime };

static const char* const kFieldNames[]{ "on",     "bypass",  "lock",      "freq", "q",        "reduction",
                                        "attack", "release", "threshold", "mode", "tracking", "channel" };

juce::String ParameterManager::filterId (int i, FilterField f)
{
    return "f" + juce::String (i + 1).paddedLeft ('0', 2) + "_" + kFieldNames[(int)f];
}

static Range logRange (float lo, float hi)
{
    return { lo, hi, [] (float a, float b, float t) { return a * std::pow (b / a, t); },
             [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
             [] (float a, float b, float v)
             {
                 return juce::jlimit (a, b, v);
             } };
}

static juce::String hzText (float v, int)
{
    return v >= 1000 ? juce::String (v / 1000, 2) + " kHz" : juce::String (v, 1) + " Hz";
}

static float hzValue (const juce::String& t)
{
    const auto s = t.toLowerCase();
    const float v = s.getFloatValue();
    return s.contains ("k") ? v * 1000 : v;
}

APVTS::ParameterLayout ParameterManager::createLayout()
{
    APVTS::ParameterLayout layout;
    auto fl = [] (const juce::String& id, const juce::String& name, Range r, float def, const juce::String& unit, int decimals = 1)
    {
        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID{ id, 1 }, name, r, def,
            juce::AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction (
                [decimals, unit] (float v, int) { return (decimals > 0 ? juce::String (v, decimals) : juce::String (juce::roundToInt (v))) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    auto hz = [] (const juce::String& id, const juce::String& name, float lo, float hi, float def)
    {
        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID{ id, 1 }, name, logRange (lo, hi), def,
            juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hzText).withValueFromStringFunction (
                hzValue));
    };
    auto pct = [&] (const char* id, const char* name, float def)
    {
        return fl (id, name, { 0, 100, 0.1f }, def, "%", 0);
    };
    auto bo = [] (const juce::String& id, const juce::String& name, bool def)
    {
        return std::make_unique<juce::AudioParameterBool> (juce::ParameterID{ id, 1 }, name, def);
    };
    auto ch = [] (const juce::String& id, const juce::String& name, juce::StringArray c, int def)
    {
        return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID{ id, 1 }, name, c, def);
    };

    using Group = juce::AudioProcessorParameterGroup;
    layout.add (std::make_unique<Group> ("io", "Input / Output", "|", fl (pid::inputGain, "Input Gain", { -24, 24, 0.1f }, 0, "dB"),
                                         fl (pid::outputGain, "Output Gain", { -24, 24, 0.1f }, 0, "dB"), pct (pid::mix, "Mix", 100),
                                         bo (pid::bypass, "Bypass", false), bo (pid::dcBlock, "DC Removal", true),
                                         ch (pid::monitor, "Monitor", { "Processed", "Removed", "Difference", "Input", "Output" }, 0),
                                         fl (pid::deltaGain, "Delta Boost", { 0, 24, 0.1f }, 0, "dB")));
    layout.add (std::make_unique<Group> (
        "detect", "Detection", "|", ch (pid::mode, "Processing Mode", { "Automatic", "Manual", "Hybrid" }, 0),
        ch (pid::quality, "Quality", { "Low Latency", "High Precision" }, 1),
        ch (pid::window, "Analysis Window", { "Hann", "Blackman-Harris" }, 0), pct (pid::sensitivity, "Detection Sensitivity", 50),
        pct (pid::confidence, "Confidence Threshold", 60),
        std::make_unique<juce::AudioParameterInt> (juce::ParameterID{ pid::maxResonances, 1 }, "Maximum Resonances", 1, 32, 12),
        fl (pid::maxReduction, "Maximum Reduction", { 0, 18, 0.1f }, 9, "dB"),
        fl (pid::minPersistence, "Minimum Persistence", { 50, 2000, 1, 0.5f }, 200, "ms", 0),
        hz (pid::detectLow, "Detection Low Limit", 20, 2000, 30), hz (pid::detectHigh, "Detection High Limit", 500, 20000, 16000),
        fl (pid::autoAttack, "Automatic Attack", { 0.5f, 500, 0.1f, 0.35f }, 15, "ms"),
        fl (pid::autoRelease, "Automatic Release", { 10, 2000, 1, 0.4f }, 150, "ms", 0), bo (pid::priority, "Resonance Priority", true),
        bo (pid::masking, "Masking Analysis", true), bo (pid::multiInstance, "Multi-Instance Link", false),
        bo (pid::useMemory, "Use Resonance Memory", true), fl (pid::learnTime, "Learn Duration", { 5, 180, 1 }, 45, "s", 0)));
    layout.add (std::make_unique<Group> ("track", "Tracking", "|", pct (pid::trackingSpeed, "Tracking Speed", 50),
                                         fl (pid::trackingRange, "Tracking Range", { 0.5f, 12, 0.1f }, 4, "st")));
    layout.add (std::make_unique<Group> (
        "protect", "Protection", "|", pct (pid::fundamentalProtection, "Fundamental Protection", 80),
        pct (pid::harmonicProtection, "Harmonic Protection", 70), bo (pid::pitchLock, "Pitch Lock", false),
        pct (pid::transparency, "Transparency", 50), fl (pid::budget, "Reduction Budget", { 6, 120, 0.5f }, 48, "dB"),
        pct (pid::transientProtection, "Transient Protection", 50), bo (pid::loudnessComp, "Loudness Compensation", false)));
    layout.add (std::make_unique<Group> (
        "stereo", "Stereo", "|", ch (pid::stereoMode, "Stereo Mode", { "Stereo Linked", "Dual Mono", "Mid/Side", "Stereo Adaptive" }, 0),
        pct (pid::channelLink, "Channel Link", 50), bo (pid::correlationProtection, "Correlation Protection", true)));

    for (int i = 0; i < rh::kMaxFilters; ++i)
    {
        auto id = [i] (FilterField f)
        {
            return filterId (i, f);
        };
        const juce::String n = "Filter " + juce::String (i + 1) + " ";
        layout.add (std::make_unique<Group> (
            "filter" + juce::String (i + 1), "Filter " + juce::String (i + 1), "|", bo (id (FilterField::On), n + "On", false),
            bo (id (FilterField::Bypass), n + "Bypass", false), bo (id (FilterField::Lock), n + "Lock", false),
            hz (id (FilterField::Freq), n + "Frequency", 20, 20000, 1000),
            std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID{ id (FilterField::Q), 1 }, n + "Q", logRange (1, 100), 8.0f,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); })),
            fl (id (FilterField::Reduction), n + "Reduction", { 0, 18, 0.01f }, 6, "dB"),
            fl (id (FilterField::Attack), n + "Attack", { 0.5f, 500, 0.1f, 0.35f }, 10, "ms"),
            fl (id (FilterField::Release), n + "Release", { 10, 2000, 1, 0.4f }, 120, "ms", 0),
            fl (id (FilterField::Threshold), n + "Threshold", { -60, 0, 0.1f }, -30, "dB"),
            ch (id (FilterField::Mode), n + "Mode", { "Static", "Dynamic", "Tracking" }, 0),
            bo (id (FilterField::Tracking), n + "Tracking", false),
            ch (id (FilterField::Channel), n + "Channel", { "Both", "L / Mid", "R / Side" }, 0)));
    }
    return layout;
}

ParameterManager::ParameterManager (APVTS& s) : state (s)
{
    static_assert (std::size (kGlobals) <= 40);
    for (size_t i = 0; i < std::size (kGlobals); ++i)
    {
        r[i] = s.getRawParameterValue (kGlobals[i]);
        jassert (r[i] != nullptr);
    }
    for (int i = 0; i < rh::kMaxFilters; ++i)
        for (int f = 0; f < (int)FilterField::Count; ++f)
            filters[(size_t)i][(size_t)f] = s.getRawParameterValue (filterId (i, (FilterField)f));
}

void ParameterManager::read (rh::EngineParams& p) const noexcept
{
    int k = 0; // same order as kGlobals
    auto f = [&]
    {
        return (double)r[k++]->load (std::memory_order_relaxed);
    };
    auto b = [&]
    {
        return f() > 0.5;
    };
    auto c = [&]
    {
        return (int)std::lround (f());
    };
    p.inputGainDb = f();
    p.outputGainDb = f();
    p.mix = f() * 0.01;
    p.bypass = b();
    p.dcBlock = b();
    p.mode = (rh::OperatingMode)c();
    p.quality = (rh::Quality)c();
    p.window = (rh::WindowType)c();
    p.sensitivity = f() * 0.01;
    p.confidenceThreshold = f() * 0.01;
    p.maxResonances = c();
    p.maxReductionDb = f();
    p.minPersistenceMs = f();
    p.detectLowHz = f();
    p.detectHighHz = f();
    p.trackingSpeed = f() * 0.01;
    p.trackingRangeSemitones = f();
    p.autoAttackMs = f();
    p.autoReleaseMs = f();
    p.fundamentalProtection = f() * 0.01;
    p.harmonicProtection = f() * 0.01;
    p.pitchLock = b();
    p.transparency = f() * 0.01;
    p.budgetDb = f();
    p.transientProtection = f() * 0.01;
    p.loudnessComp = b();
    p.stereoMode = (rh::StereoMode)c();
    p.link = f() * 0.01;
    p.correlationProtection = b();
    p.monitor = (rh::MonitorMode)c();
    p.deltaGainDb = f();
    p.priority = b();
    p.masking = b();
    p.multiInstance = b();
    p.useMemory = b();
    p.learnSeconds = f();

    for (size_t i = 0; i < rh::kMaxFilters; ++i)
    {
        auto v = [&] (FilterField x)
        {
            return (double)filters[i][(size_t)x]->load (std::memory_order_relaxed);
        };
        auto& d = p.filters[i];
        d.on = v (FilterField::On) > 0.5;
        d.bypass = v (FilterField::Bypass) > 0.5;
        d.locked = v (FilterField::Lock) > 0.5;
        d.tracking = v (FilterField::Tracking) > 0.5;
        d.freq = v (FilterField::Freq);
        d.q = v (FilterField::Q);
        d.reduction = v (FilterField::Reduction);
        d.attackMs = v (FilterField::Attack);
        d.releaseMs = v (FilterField::Release);
        d.threshold = v (FilterField::Threshold);
        d.mode = (rh::FilterMode) (int)std::lround (v (FilterField::Mode));
        d.channel = (rh::ChannelTarget) (int)std::lround (v (FilterField::Channel));
    }
}

void ParameterManager::set (const juce::String& id, float v, bool gesture) const
{
    auto& p = param (id);
    if (gesture)
        p.beginChangeGesture();
    p.setValueNotifyingHost (p.convertTo0to1 (v));
    if (gesture)
        p.endChangeGesture();
}

int ParameterManager::freeSlot() const
{
    for (int i = 0; i < rh::kMaxFilters; ++i)
        if (filterValue (i, FilterField::On) < 0.5f)
            return i;
    return -1;
}

int ParameterManager::createFilter (double freq, double q, double red, rh::FilterMode m, double thr, int channel) const
{
    const int i = freeSlot();
    if (i < 0)
        return -1;
    setFilter (i, FilterField::Freq, (float)freq);
    setFilter (i, FilterField::Q, (float)q);
    setFilter (i, FilterField::Reduction, (float)red);
    setFilter (i, FilterField::Mode, (float)m);
    setFilter (i, FilterField::Threshold, (float)thr);
    setFilter (i, FilterField::Channel, (float)channel);
    setFilter (i, FilterField::Tracking, m == rh::FilterMode::Tracking ? 1.0f : 0.0f);
    setFilter (i, FilterField::Bypass, 0);
    setFilter (i, FilterField::Lock, 0);
    setFilter (i, FilterField::On, 1);
    return i;
}

bool ParameterManager::removeFilter (int i) const
{
    if (filterValue (i, FilterField::Lock) > 0.5f)
        return false;
    setFilter (i, FilterField::On, 0);
    return true;
}
