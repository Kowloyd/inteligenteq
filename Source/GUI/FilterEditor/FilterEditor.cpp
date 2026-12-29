#include "FilterEditor.h"
using namespace ui;
static constexpr FilterField kKnobs[]{ FilterField::Freq,   FilterField::Q,       FilterField::Reduction,
                                       FilterField::Attack, FilterField::Release, FilterField::Threshold };

FilterEditor::FilterEditor (EditorContext& c) : ctx (c)
{
    for (auto* n : { "FREQUENCY", "Q", "REDUCTION", "ATTACK", "RELEASE", "THRESHOLD" })
        addAndMakeVisible (knobs.add (new Knob (n, col::petrolHi)));
    for (auto* b : { &prev, &next, &create, &remove })
        addAndMakeVisible (style (*b));
    for (auto* x : std::initializer_list<juce::Component*>{ &mode, &channel, &tracking, &bypass, &lock })
        addAndMakeVisible (x);
    prev.onClick = [this]
    {
        ctx.selectFilter ((ctx.selectedFilter + rh::kMaxFilters - 1) % rh::kMaxFilters);
    };
    next.onClick = [this]
    {
        ctx.selectFilter ((ctx.selectedFilter + 1) % rh::kMaxFilters);
    };
    create.onClick = [this]
    {
        ctx.proc.undo.beginNewTransaction ("Add filter");
        if (ctx.params.filterValue (ctx.selectedFilter, FilterField::On) < 0.5f)
        {
            ctx.params.setFilter (ctx.selectedFilter, FilterField::On, 1);
            return;
        }
        if (const int i = ctx.params.createFilter (1000, 8, 6, rh::FilterMode::Static, -30); i >= 0)
            ctx.selectFilter (i);
        else
            showError (this, juce::Result::fail ("All 32 filters are in use. Delete one first."));
    };
    remove.onClick = [this]
    {
        ctx.proc.undo.beginNewTransaction ("Delete filter");
        ctx.params.removeFilter (ctx.selectedFilter);
    };
    tracking.setTooltip ("Follows the detected resonance inside the tracking range");
    lock.setTooltip ("Protects this filter from edits, tracking and deletion");
    rebind();
}

void FilterEditor::rebind()
{
    if (bound == ctx.selectedFilter)
        return;
    bound = ctx.selectedFilter;
    auto id = [this] (FilterField f)
    {
        return ParameterManager::filterId (bound, f);
    };
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->attach (ctx.apvts, id (kKnobs[i]));
    mode.attach (ctx.apvts, id (FilterField::Mode));
    channel.attach (ctx.apvts, id (FilterField::Channel));
    ta.reset();
    ba.reset();
    la.reset();
    ta = std::make_unique<BA> (ctx.apvts, id (FilterField::Tracking), tracking);
    ba = std::make_unique<BA> (ctx.apvts, id (FilterField::Bypass), bypass);
    la = std::make_unique<BA> (ctx.apvts, id (FilterField::Lock), lock);
    refresh();
    repaint();
}

void FilterEditor::refresh()
{
    const bool on = ctx.params.filterValue (bound, FilterField::On) > 0.5f, lk = ctx.params.filterValue (bound, FilterField::Lock) > 0.5f,
               dyn = ctx.params.filterValue (bound, FilterField::Mode) > 0.5f;
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setEnabled (on && ! lk && (i < 3 || dyn));
    for (auto* x : std::initializer_list<juce::Component*>{ &mode, &channel, &tracking, &bypass, &remove })
        x->setEnabled (on && ! lk);
    lock.setEnabled (on);
    create.setButtonText (on ? "ADD FILTER" : "ENABLE");
    repaint (0, 0, getWidth(), 34);
}

void FilterEditor::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto h = r.removeFromTop (22);
    h.removeFromLeft (96);
    prev.setBounds (h.removeFromLeft (24));
    h.removeFromLeft (4);
    next.setBounds (h.removeFromLeft (24));
    remove.setBounds (h.removeFromRight (72));
    h.removeFromRight (6);
    create.setBounds (h.removeFromRight (90));
    auto b = r.removeFromBottom (54);
    r.removeFromTop (6);
    r.removeFromBottom (4);
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (r.removeFromLeft (r.getWidth() / (knobs.size() - i)));
    auto b1 = b.removeFromTop (24);
    b.removeFromTop (6);
    mode.setBounds (b1.removeFromLeft (b1.getWidth() / 2 - 4));
    b1.removeFromLeft (8);
    channel.setBounds (b1);
    const int w = b.getWidth() / 3;
    tracking.setBounds (b.removeFromLeft (w));
    bypass.setBounds (b.removeFromLeft (w));
    lock.setBounds (b);
}

void FilterEditor::paint (juce::Graphics& g)
{
    panel (g, getLocalBounds());
    const bool on = ctx.params.filterValue (bound, FilterField::On) > 0.5f;
    const auto& m = ctx.proc.engine.filters.meters[(size_t)bound];
    g.setColour (on ? col::text : col::dim);
    g.setFont (font (14, true));
    g.drawText ("FILTER " + juce::String (bound + 1), 12, 8, 90, 22, juce::Justification::centredLeft);
    g.setFont (font (12));
    g.setColour (m.owner == 0 ? col::dim : col::amber);
    g.drawText (m.owner == 0 ? juce::String ("off")
                             : juce::String (-juce::jmax (m.red.load(), m.red2.load()), 1) + " dB" + (m.owner == 1 ? "  auto" : ""),
                164, 8, 90, 22, juce::Justification::centredLeft);
}
