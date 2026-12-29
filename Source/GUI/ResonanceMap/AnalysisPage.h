#pragma once
#include "../MainWindow/EditorContext.h"

/** Spectral history (spectrogram with resonance trajectories) and the note-aware resonance map. */
class AnalysisPage : public juce::Component, public Refreshable
{
public:
    explicit AnalysisPage (EditorContext&);
    void paint (juce::Graphics&) override;
    void refresh () override;

private:
    void paintKeyboard (juce::Graphics&, juce::Rectangle<int>);
    EditorContext& ctx;
    juce::Image image{ juce::Image::RGB, rh::kDisplayPoints, 360, true };
    int row = 0;
    uint32_t lastFrame = 0;
    bool lastLinear = false;
    std::vector<rh::MemoryEntry> memory;
    int tick = 0;
};
