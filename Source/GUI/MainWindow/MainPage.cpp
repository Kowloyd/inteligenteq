#include "Pages.h"
using namespace ui;

MainPage::MainPage (EditorContext& c) : filter (c), spectrum (c), list (c), meters (c)
{
    for (auto* x : std::initializer_list<juce::Component*>{ &spectrum, &list, &filter, &meters, &stereo, &quality })
        addAndMakeVisible (x);
    for (auto [id, n] : { std::pair{ pid::sensitivity, "SENSITIVITY" },
                          { pid::transparency, "TRANSPARENCY" },
                          { pid::maxReduction, "MAX REDUCTION" },
                          { pid::maxResonances, "MAX RESONANCES" },
                          { pid::trackingSpeed, "TRACKING SPEED" },
                          { pid::fundamentalProtection, "FUNDAMENTAL PROT." } })
    {
        auto* k = knobs.add (new Knob (n));
        k->attach (c.apvts, id);
        addAndMakeVisible (k);
    }
    stereo.attach (c.apvts, pid::stereoMode);
    quality.attach (c.apvts, pid::quality);
}

void MainPage::resized()
{
    auto r = getLocalBounds().reduced (12, 6);
    meters.setBounds (r.removeFromRight (176));
    r.removeFromRight (8);
    globals = r.removeFromBottom (104);
    r.removeFromBottom (8);
    auto low = r.removeFromBottom (214);
    r.removeFromBottom (8);
    spectrum.setBounds (r);
    list.setBounds (low.removeFromLeft (572));
    low.removeFromLeft (8);
    filter.setBounds (low);
    auto k = globals.reduced (10, 8).withTrimmedLeft (54);
    auto side = k.removeFromRight (190).withTrimmedTop (14);
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (k.removeFromLeft (k.getWidth() / (knobs.size() - i)));
    quality.setBounds (side.removeFromTop (24).withTrimmedLeft (60));
    side.removeFromTop (8);
    stereo.setBounds (side.removeFromTop (24).withTrimmedLeft (60));
}

void MainPage::paint (juce::Graphics& g)
{
    panel (g, globals, "GLOBAL");
    g.setColour (col::dim);
    g.setFont (font (12));
    g.drawText ("Quality", quality.getX() - 60, quality.getY(), 56, 24, juce::Justification::centredLeft);
    g.drawText ("Stereo", stereo.getX() - 60, stereo.getY(), 56, 24, juce::Justification::centredLeft);
}

void MainPage::refresh()
{
    spectrum.refresh();
    list.refresh();
    filter.refresh();
    meters.refresh();
}
