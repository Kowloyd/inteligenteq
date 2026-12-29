#include "Pages.h"
using namespace ui;

struct SettingsPage::Item : juce::Component
{
    Item (EditorContext& c, const juce::String& id)
    {
        auto* p = c.apvts.getParameter (id);
        name = p->getName (40);
        if (dynamic_cast<juce::AudioParameterBool*> (p))
        {
            ba = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (c.apvts, id, toggle);
            addAndMakeVisible (toggle);
            toggle.setTitle (name);
        }
        else if (dynamic_cast<juce::AudioParameterChoice*> (p))
        {
            choice.attach (c.apvts, id);
            addAndMakeVisible (choice);
            choice.setTitle (name);
        }
        else
        {
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 72, 20);
            sa = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (c.apvts, id, slider);
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
            slider.setTitle (name);
            slider.setColour (juce::Slider::trackColourId, col::petrolHi);
            addAndMakeVisible (slider);
        }
    }

    void resized () override
    {
        auto r = getLocalBounds().withTrimmedLeft (160);
        toggle.setBounds (r.removeFromLeft (toggle.isVisible() && ba ? 40 : 0));
        choice.setBounds (getLocalBounds().withTrimmedLeft (160).reduced (0, 2));
        slider.setBounds (getLocalBounds().withTrimmedLeft (156));
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::metal);
        g.setFont (font (13));
        g.drawFittedText (name, getLocalBounds().removeFromLeft (158), juce::Justification::centredLeft, 1);
    }

    juce::String name;
    juce::Slider slider;
    juce::ToggleButton toggle;
    Choice choice;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> ba;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sa;
};

SettingsPage::SettingsPage (EditorContext& c, std::function<void (float)> setScale) : ctx (c)
{
    auto add = [&] (const char* t, std::initializer_list<const char*> ids)
    {
        auto* g = groups.add (new Group{ t, {} });
        for (auto* id : ids)
            addAndMakeVisible (g->items.add (new Item (c, id)));
    };
    add ("DETECTION", { pid::sensitivity, pid::confidence, pid::minPersistence, pid::detectLow, pid::detectHigh, pid::window, pid::quality,
                        pid::priority, pid::masking });
    add ("MUSICAL PROTECTION", { pid::fundamentalProtection, pid::harmonicProtection, pid::pitchLock, pid::transientProtection,
                                 pid::transparency, pid::budget, pid::loudnessComp });
    add ("AUTOMATIC FILTERS", { pid::maxResonances, pid::maxReduction, pid::autoAttack, pid::autoRelease, pid::trackingSpeed,
                                pid::trackingRange, pid::useMemory });
    add ("STEREO", { pid::stereoMode, pid::channelLink, pid::correlationProtection });
    add ("INPUT / OUTPUT", { pid::inputGain, pid::outputGain, pid::mix, pid::dcBlock });
    add ("INSTANCES", { pid::multiInstance });
    int i = 1;
    for (int s : { 50, 75, 100, 125, 150 })
        scale.addItem (juce::String (s) + " %", i++);
    scale.setText (juce::String (juce::roundToInt (c.proc.editorScale.load() * 100)) + " %", juce::dontSendNotification);
    scale.onChange = [this, setScale]
    {
        if (const int v = scale.getText().getIntValue(); v >= 50)
            setScale ((float)v / 100);
    };
    addAndMakeVisible (scale);
}

SettingsPage::~SettingsPage() = default;

void SettingsPage::resized()
{
    auto r = getLocalBounds().reduced (12, 6);
    const int w = (r.getWidth() - 16) / 3;
    juce::Rectangle<int> cols[3];
    for (auto& c : cols)
    {
        c = r.removeFromLeft (w);
        r.removeFromLeft (8);
    }
    static constexpr int where[]{ 0, 1, 2, 0, 1, 2 };
    for (int i = 0; i < groups.size(); ++i)
    {
        auto& c = cols[where[i]];
        auto* g = groups[i];
        auto box = c.removeFromTop (34 + g->items.size() * 32 + 6);
        c.removeFromTop (8);
        box.removeFromTop (28);
        for (auto* it : g->items)
            it->setBounds (box.removeFromTop (32).reduced (12, 3));
    }
    about = juce::Rectangle<int> (cols[0].getX(), juce::jmax (cols[0].getY(), cols[1].getY(), cols[2].getY()), getWidth() - 24, 0)
                .withHeight (86);
    scale.setBounds (about.getX() + 110, about.getY() + 28, 90, 24);
}

void SettingsPage::refresh()
{
    if (++tick % 10 != 1)
        return;
    auto& e = ctx.proc.engine;
    const auto pct = [] (float v)
    {
        return juce::String (v * 100, 1) + " %";
    };
    stats = "Sample rate " + juce::String (ctx.sampleRate() / 1000, 1) + " kHz     Plugin latency " +
            juce::String (ctx.proc.getLatencySamples()) + " samples     Audio thread load " + pct (e.audioLoad) +
            "     Analysis thread load " + pct (e.analysisLoad) + "     Skipped analysis frames " + juce::String (e.droppedFrames());
    repaint (about);
}

void SettingsPage::paint (juce::Graphics& g)
{
    for (auto* gr : groups)
    {
        auto a = gr->items.getFirst()->getBounds().getUnion (gr->items.getLast()->getBounds()).expanded (12, 6);
        panel (g, a.withTop (a.getY() - 22), gr->title);
    }
    panel (g, about, "INTERFACE AND SYSTEM");
    g.setColour (col::metal);
    g.setFont (font (13));
    g.drawText ("Interface size", about.getX() + 12, about.getY() + 28, 95, 24, juce::Justification::centredLeft);
    g.drawText (stats, about.getX() + 220, about.getY() + 28, about.getWidth() - 230, 24, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (font (12));
    g.drawText (juce::String ("Resonance Hunter ") + RH_VERSION +
                    "     Built with JUCE. VST is a registered trademark of Steinberg Media Technologies GmbH.",
                about.getX() + 12, about.getY() + 58, about.getWidth() - 24, 18, juce::Justification::centredLeft);
}
