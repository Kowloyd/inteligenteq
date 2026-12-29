#pragma once
#include "../FilterEditor/FilterEditor.h"
#include "../Metering/MeterPanel.h"
#include "../ResonanceMap/ResonanceList.h"
#include "../Spectrum/SpectrumView.h"

class MainPage : public juce::Component, public Refreshable
{
public:
    explicit MainPage (EditorContext&);
    void paint (juce::Graphics&) override;
    void resized () override;
    void refresh () override;
    FilterEditor filter;

private:
    SpectrumView spectrum;
    ResonanceList list;
    MeterPanel meters;
    juce::OwnedArray<ui::Knob> knobs;
    ui::Choice stereo, quality;
    juce::Rectangle<int> globals;
};

class SettingsPage : public juce::Component, public Refreshable
{
public:
    SettingsPage (EditorContext&, std::function<void (float)> setScale);
    ~SettingsPage() override;
    void paint (juce::Graphics&) override;
    void resized () override;
    void refresh () override;

private:
    struct Item;

    struct Group
    {
        juce::String title;
        juce::OwnedArray<Item> items;
    };

    EditorContext& ctx;
    juce::OwnedArray<Group> groups;
    juce::ComboBox scale;
    juce::String stats;
    int tick = 0;
    juce::Rectangle<int> about;
};
