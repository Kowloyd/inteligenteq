#pragma once
#include "../../PluginProcessor.h"
#include "../Components/LookAndFeel.h"

/** State shared by the editor's pages. All of it lives on the message thread. */
struct EditorContext
{
    explicit EditorContext (ResonanceHunterProcessor& pr) : proc (pr), params (pr.params), apvts (pr.state) {}

    ResonanceHunterProcessor& proc;
    ParameterManager& params;
    juce::AudioProcessorValueTreeState& apvts;

    rh::AnalysisSnapshot snap; // what is displayed; stays unchanged while frozen
    bool frozen = false;
    int selectedFilter = 0;
    uint32_t selectedResonance = 0;
    std::function<void()> filterSelectionChanged;

    void selectFilter (int i)
    {
        selectedFilter = juce::jlimit (0, rh::kMaxFilters - 1, i);
        if (filterSelectionChanged)
            filterSelectionChanged();
    }

    double sampleRate () const { return proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0; }

    rh::OperatingMode mode () const { return (rh::OperatingMode) (int)params.value (pid::mode); }

    /** User filter within 35 cents of hz, or -1. */
    int userFilterAt (double hz) const
    {
        for (int i = 0; i < rh::kMaxFilters; ++i)
            if (params.filterValue (i, FilterField::On) > 0.5f &&
                std::abs (rh::centsBetween (params.filterValue (i, FilterField::Freq), hz)) < 35)
                return i;
        return -1;
    }

    /** Turns a detected resonance into a user filter. Existing user filters are never overwritten. */
    int accept (const rh::ResonanceInfo& r, bool lock)
    {
        if (const int e = userFilterAt (r.freq); e >= 0)
        {
            selectFilter (e);
            return e;
        }
        proc.undo.beginNewTransaction ("Accept resonance");
        const auto m = r.cls == rh::ResonanceClass::Moving ? rh::FilterMode::Tracking : rh::FilterMode::Dynamic;
        const int i = params.createFilter (r.freq, r.suggestedQ, juce::jmax (1.0f, r.reduction), m,
                                           juce::jlimit (-60.0f, 0.0f, r.threshold), r.channel);
        if (i >= 0)
        {
            if (lock)
                params.setFilter (i, FilterField::Lock, 1);
            selectFilter (i);
        }
        return i;
    }

    void remember (const rh::ResonanceInfo& r, rh::Approval a)
    {
        proc.engine.analysis.memory.remember (r.freq, r.db, r.suggestedQ, r.reduction, r.confidence, r.cls, a);
    }

    const rh::ResonanceInfo* find (uint32_t id) const
    {
        for (int i = 0; i < snap.count; ++i)
            if (snap.resonances[(size_t)i].id == id)
                return &snap.resonances[(size_t)i];
        return nullptr;
    }
};

/** Pages and panels that follow the 30 Hz display clock. */
struct Refreshable
{
    virtual ~Refreshable() = default;
    virtual void refresh () = 0;
};

inline juce::Colour classColour (rh::ResonanceClass c)
{
    switch (c)
    {
    case rh::ResonanceClass::Static: return ui::col::amber;
    case rh::ResonanceClass::Dynamic: return juce::Colour (0xfff5cf6a);
    case rh::ResonanceClass::Moving: return juce::Colour (0xffe97f4a);
    case rh::ResonanceClass::Transient:
    default: return ui::col::dim;
    }
}

inline const char* className (rh::ResonanceClass c)
{
    static const char* n[]{ "STATIC", "DYNAMIC", "MOVING", "TRANSIENT" };
    return n[(int)c];
}
