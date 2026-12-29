#pragma once
#include "../MainWindow/EditorContext.h"

/** Input/output meters, gain reduction, correlation and the monitor selector. */
class MeterPanel : public juce::Component, public Refreshable
{
public:
    explicit MeterPanel (EditorContext&);
    void paint (juce::Graphics&) override;
    void resized () override;

    void refresh () override { repaint(); }

private:
    EditorContext& ctx;
    ui::Knob in{ "INPUT" }, out{ "OUTPUT" }, mix{ "MIX" }, boost{ "DELTA BOOST", ui::col::amber };
    ui::Segmented monitor;
    juce::Rectangle<int> meters, corr;
};
