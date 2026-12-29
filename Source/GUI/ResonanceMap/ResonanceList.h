#pragma once
#include "../MainWindow/EditorContext.h"

/** Table of detected resonances with the accept / reject / lock / disable / save actions. */
class ResonanceList : public juce::Component, public Refreshable, private juce::TableListBoxModel
{
public:
    explicit ResonanceList (EditorContext&);

    void paint (juce::Graphics& g) override { ui::panel (g, getLocalBounds(), "RESONANCES"); }

    void resized () override;
    void refresh () override;

private:
    int getNumRows () override { return (int)rows.size(); }

    void paintRowBackground (juce::Graphics&, int, int, int, bool) override;
    void paintCell (juce::Graphics&, int, int, int, int, bool) override;

    void cellClicked (int r, int, const juce::MouseEvent&) override
    {
        if (juce::isPositiveAndBelow (r, (int)rows.size()))
            ctx.selectedResonance = rows[(size_t)r].id;
    }

    void cellDoubleClicked (int, int, const juce::MouseEvent&) override { act (0); }

    void act (int);
    EditorContext& ctx;
    std::vector<rh::ResonanceInfo> rows;
    juce::TableListBox table;
    juce::TextButton accept{ "ACCEPT" }, lock{ "ACCEPT + LOCK" }, reject{ "REJECT" }, disable{ "DISABLE" }, save{ "SAVE" };
};
