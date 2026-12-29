#pragma once
#include "../MainWindow/EditorContext.h"

/** Edits the selected user filter. */
class FilterEditor : public juce::Component, public Refreshable
{
public:
    explicit FilterEditor (EditorContext&);
    void paint (juce::Graphics&) override;
    void resized () override;
    void refresh () override;
    void rebind ();

private:
    EditorContext& ctx;
    int bound = -1;
    juce::TextButton prev{ "<" }, next{ ">" }, create{ "ADD FILTER" }, remove{ "DELETE" };
    juce::OwnedArray<ui::Knob> knobs;
    ui::Choice mode, channel;
    juce::ToggleButton tracking{ "Tracking" }, bypass{ "Bypass" }, lock{ "Lock" };
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<BA> ta, ba, la;
};
