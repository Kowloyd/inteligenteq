#include "ResonanceList.h"
using namespace ui;

ResonanceList::ResonanceList (EditorContext& c) : ctx (c)
{
    auto& h = table.getHeader();
    const int f = juce::TableHeaderComponent::notSortable & ~juce::TableHeaderComponent::draggable;
    int id = 1;
    for (auto [n, w] : { std::pair{ "ID", 44 },
                         { "FREQUENCY", 88 },
                         { "Q", 44 },
                         { "REDUCTION", 80 },
                         { "CONFIDENCE", 92 },
                         { "CLASS", 82 },
                         { "STATUS", 118 } })
        h.addColumn (n, id++, w, 30, -1, f);
    table.setModel (this);
    table.setRowHeight (20);
    table.setHeaderHeight (20);
    addAndMakeVisible (table);
    int k = 0;
    for (auto* b : { &accept, &lock, &reject, &disable, &save })
    {
        b->onClick = [this, i = k++]
        {
            act (i);
        };
        addAndMakeVisible (style (*b));
    }
    accept.setTooltip ("Creates a filter you own from the suggestion; edit it on the right");
    reject.setTooltip ("Ignores this frequency from now on (undo it on the Memory page)");
    disable.setTooltip ("Bypasses your filter at this frequency");
    save.setTooltip ("Stores the resonance in the memory as approved");
}

void ResonanceList::resized()
{
    auto r = getLocalBounds().reduced (8);
    r.removeFromTop (16);
    auto b = r.removeFromBottom (22);
    r.removeFromBottom (6);
    table.setBounds (r);
    for (auto [c, w] :
         { std::pair<juce::TextButton*, int>{ &accept, 84 }, { &lock, 118 }, { &reject, 84 }, { &disable, 84 }, { &save, 84 } })
    {
        c->setBounds (b.removeFromLeft (w));
        b.removeFromLeft (6);
    }
}

void ResonanceList::refresh()
{
    rows.clear();
    const float thr = ctx.params.value (pid::confidence) * 0.01f;
    for (int i = 0; i < ctx.snap.count; ++i)
        if (auto& r = ctx.snap.resonances[(size_t)i]; r.confidence >= thr * 0.75f || r.slot >= 0 || r.id == ctx.selectedResonance)
            rows.push_back (r);
    std::sort (rows.begin(), rows.end(), [] (auto& a, auto& b) { return a.freq < b.freq; }); // stable order while values change
    table.updateContent();
    int sel = -1;
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].id == ctx.selectedResonance)
            sel = (int)i;
    if (sel >= 0)
        table.selectRow (sel, true);
    else
        table.deselectAllRows();
    for (auto* b : { &accept, &lock, &reject, &save })
        b->setEnabled (sel >= 0);
    disable.setEnabled (sel >= 0 && ctx.userFilterAt (rows[(size_t)sel].freq) >= 0);
    table.repaint();
}

void ResonanceList::paintRowBackground (juce::Graphics& g, int r, int, int, bool sel)
{
    g.fillAll (sel ? col::petrol.withAlpha (0.55f) : r % 2 ? col::panel.withAlpha (0.5f) : col::well);
}

void ResonanceList::paintCell (juce::Graphics& g, int r, int c, int w, int h, bool)
{
    if (! juce::isPositiveAndBelow (r, (int)rows.size()))
        return;
    const auto& x = rows[(size_t)r];
    juce::String t;
    auto colour = col::text;
    const int user = ctx.userFilterAt (x.freq);
    switch (c)
    {
    case 1:
        t = juce::String (x.id / 2) + (x.channel == 0 ? "" : x.channel == 1 ? " A" : " B");
        colour = col::dim;
        break;
    case 2: t = hz (x.freq); break;
    case 3: t = juce::String (juce::roundToInt (x.q)); break;
    case 4:
    {
        const float live = x.slot >= 0 ? juce::jmax (ctx.proc.engine.filters.meters[(size_t)x.slot].red.load(),
                                                     ctx.proc.engine.filters.meters[(size_t)x.slot].red2.load())
                                       : x.reduction;
        t = juce::String (-live, 1) + " dB";
        if (x.slot < 0)
            colour = col::dim;
        break;
    }
    case 5:
    {
        const auto b = juce::Rectangle<int> (w, h).reduced (5, 7).toFloat();
        g.setColour (col::panelHi);
        g.fillRect (b.withWidth (44));
        g.setColour (col::amber);
        g.fillRect (b.withWidth (44 * x.confidence));
        g.setColour (col::text);
        g.setFont (font (12));
        g.drawText (juce::String (juce::roundToInt (x.confidence * 100)) + "%", 53, 0, 36, h, juce::Justification::centredLeft);
        return;
    }
    case 6:
        t = className (x.cls);
        colour = classColour (x.cls);
        break;
    case 7:
        t = user >= 0                                 ? "FILTER " + juce::String (user + 1)
            : x.slot >= 0                             ? "AUTO " + juce::String (x.slot + 1)
            : ctx.mode() == rh::OperatingMode::Hybrid ? juce::String ("SUGGESTED")
                                                      : juce::String ("-");
        if (x.harmonicity > 0.5f && x.harmonic > 0)
            t << (x.harmonic == 1 ? "  fund." : "  h" + juce::String (x.harmonic));
        if (x.shared)
            t << "  shared";
        break;
    default: break;
    }
    g.setColour (colour);
    g.setFont (font (12.5f));
    g.drawFittedText (t, 5, 0, w - 6, h, juce::Justification::centredLeft, 1);
}

void ResonanceList::act (int what)
{
    const auto it = std::find_if (rows.begin(), rows.end(), [this] (auto& r) { return r.id == ctx.selectedResonance; });
    if (it == rows.end())
        return;
    const auto r = *it;
    switch (what)
    {
    case 0:
    case 1:
        if (ctx.accept (r, what == 1) < 0)
            showError (this, juce::Result::fail ("All 32 filters are in use. Delete one first."));
        break;
    case 2: ctx.remember (r, rh::Approval::Ignored); break;
    case 3:
        if (const int i = ctx.userFilterAt (r.freq); i >= 0)
            ctx.params.setFilter (i, FilterField::Bypass, 1);
        break;
    default: ctx.remember (r, rh::Approval::Approved); break;
    }
}
