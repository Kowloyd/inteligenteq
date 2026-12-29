#pragma once
#include "GUI/FilterMatrix/FilterMatrix.h"
#include "GUI/MainWindow/Pages.h"
#include "GUI/MemoryPanel/MemoryPanel.h"
#include "GUI/ResonanceMap/AnalysisPage.h"
#include "PluginProcessor.h"

/** The interface is laid out once at 1200 x 820 and scaled as a whole (50-150 %). */
class ResonanceHunterEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int kW = 1200, kH = 820;
    explicit ResonanceHunterEditor (ResonanceHunterProcessor&);
    ~ResonanceHunterEditor() override;

    void paint (juce::Graphics& g) override { g.fillAll (ui::col::bg); }

    void resized () override;
    void showPage (int);

    static juce::StringArray pageNames () { return { "MAIN", "ANALYSIS", "FILTER MATRIX", "RESONANCE MEMORY", "SETTINGS" }; }

private:
    struct Header : juce::Component
    {
        void paint (juce::Graphics&) override;
    };

    void timerCallback () override;
    void presetMenu ();
    void refreshPresetName ();
    void stepPreset (int);

    ResonanceHunterProcessor& proc;
    ui::LookAndFeel lnf;
    EditorContext ctx;
    juce::Component content;
    Header header;
    juce::OwnedArray<juce::TextButton> tabs;
    juce::TextButton preset, prev{ "<" }, next{ ">" }, bypass{ "BYPASS" }, undo{ "UNDO" }, redo{ "REDO" };
    ui::Segmented mode;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;
    std::array<std::unique_ptr<juce::Component>, 5> pages;
    int page = -1;
    bool sized = false;
    juce::TooltipWindow tooltips{ this, 600 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonanceHunterEditor)
};
