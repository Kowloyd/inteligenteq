#pragma once
#include "../MainWindow/EditorContext.h"

/** Learn sessions, resonance history, approval and the profile library. */
class MemoryPanel : public juce::Component, public Refreshable, private juce::TableListBoxModel
{
public:
    explicit MemoryPanel (EditorContext&);
    void paint (juce::Graphics&) override;
    void resized () override;
    void refresh () override;

private:
    int getNumRows () override { return (int)rows.size(); }

    void paintRowBackground (juce::Graphics&, int, int, int, bool) override;
    void paintCell (juce::Graphics&, int, int, int, int, bool) override;
    void selected (const std::function<void (const rh::MemoryEntry&)>&);
    void reloadProfiles (const juce::String& select = {});
    void exportTo (bool json);
    void reload ();
    EditorContext& ctx;
    std::vector<rh::MemoryEntry> rows;
    juce::TableListBox table;
    int tick = 0;
    double progress = 0;
    bool learning = false;
    juce::String status;
    juce::TextButton learn{ "START LEARNING" }, clear{ "CLEAR MEMORY" }, approve{ "APPROVE" }, ignore{ "IGNORE" }, pending{ "RESET" },
        remove{ "REMOVE" }, toFilter{ "CREATE FILTER" }, save{ "SAVE AS..." }, load{ "LOAD" }, rename{ "RENAME" }, del{ "DELETE" },
        csv{ "EXPORT CSV" }, json{ "EXPORT JSON" };
    juce::Slider time{ juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::ComboBox profiles;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> timeAtt;
    std::unique_ptr<juce::FileChooser> chooser;
};
