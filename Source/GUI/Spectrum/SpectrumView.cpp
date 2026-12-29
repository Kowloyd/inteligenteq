#include "SpectrumView.h"
using namespace ui;

SpectrumView::SpectrumView (EditorContext& c) : ctx (c)
{
    for (auto* b : { &freeze, &axis, &hold, &out })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (style (*b));
    }
    auto& a = ctx.proc.engine.analysis;
    out.setToggleState (true, juce::dontSendNotification);
    axis.setToggleState (a.linearAxis, juce::dontSendNotification);
    freeze.setTooltip ("Holds the displayed analysis. Audio processing continues.");
    freeze.onClick = [this]
    {
        ctx.frozen = freeze.getToggleState();
    };
    axis.setTooltip ("Linear instead of logarithmic frequency axis");
    axis.onClick = [this, &a]
    {
        a.linearAxis = axis.getToggleState();
    };
    hold.onClick = [this, &a]
    {
        a.resetHold = true;
        repaint();
    };
    out.onClick = [this]
    {
        repaint();
    };
    fft.addItemList ({ "FFT 2048", "FFT 8192", "FFT 16384" }, 1);
    fft.setSelectedId (a.displayRes + 1, juce::dontSendNotification);
    fft.onChange = [this, &a]
    {
        a.displayRes = fft.getSelectedId() - 1;
    };
    fft.setTooltip ("Resolution of the display. The detector always uses all three.");
    addAndMakeVisible (fft);
}

void SpectrumView::resized()
{
    auto r = getLocalBounds().reduced (8);
    auto bar = r.removeFromTop (22);
    fft.setBounds (bar.removeFromRight (100));
    for (auto* b : { &out, &hold, &axis, &freeze })
    {
        bar.removeFromRight (5);
        b->setBounds (bar.removeFromRight (84));
    }
    r.removeFromTop (5);
    plot = r.withTrimmedLeft (30).withTrimmedBottom (18).withTrimmedRight (4);
}

void SpectrumView::refresh()
{
    repaint();
}

float SpectrumView::xFor (double f) const
{
    f = juce::jlimit (rh::kMinFreq, rh::kMaxFreq, f);
    const double t = ctx.snap.linearAxis ? (f - rh::kMinFreq) / (rh::kMaxFreq - rh::kMinFreq)
                                         : std::log (f / rh::kMinFreq) / std::log (rh::kMaxFreq / rh::kMinFreq);
    return (float)(plot.getX() + t * plot.getWidth());
}

double SpectrumView::hzFor (float x) const
{
    const double t = juce::jlimit (0.0, 1.0, (x - plot.getX()) / (double)plot.getWidth());
    return ctx.snap.linearAxis ? rh::kMinFreq + t * (rh::kMaxFreq - rh::kMinFreq)
                               : rh::kMinFreq * std::pow (rh::kMaxFreq / rh::kMinFreq, t);
}

juce::Path SpectrumView::trace (const std::array<float, rh::kDisplayPoints>& d, bool close) const
{
    juce::Path p;
    const float dx = (float)plot.getWidth() / (rh::kDisplayPoints - 1);
    for (int i = 0; i < rh::kDisplayPoints; ++i)
    {
        const float x = (float)plot.getX() + dx * (float)i, y = yFor (juce::jlimit (-112.0f, 3.0f, d[(size_t)i]));
        if (i)
            p.lineTo (x, y);
        else
            p.startNewSubPath (x, y);
    }
    if (close)
    {
        p.lineTo ((float)plot.getRight(), (float)plot.getBottom() + 2);
        p.lineTo ((float)plot.getX(), (float)plot.getBottom() + 2);
        p.closeSubPath();
    }
    return p;
}

void SpectrumView::paint (juce::Graphics& g)
{
    panel (g, getLocalBounds(), "SPECTRUM");
    g.setColour (col::well);
    g.fillRect (plot);
    const auto& s = ctx.snap;
    const auto pf = plot.toFloat();
    g.setFont (font (11));
    static constexpr int logT[]{ 20,  30,  40,   50,   60,   80,   100,  200,  300,  400,   500,
                                 600, 800, 1000, 2000, 3000, 4000, 5000, 6000, 8000, 10000, 20000 },
        linT[]{ 2000, 4000, 6000, 8000, 10000, 12000, 14000, 16000, 18000, 20000 };
    auto tick = [&] (int f, bool label)
    {
        const float x = xFor (f);
        g.setColour (col::edge.withAlpha (label ? 0.8f : 0.35f));
        g.drawVerticalLine ((int)x, pf.getY(), pf.getBottom());
        if (label)
        {
            g.setColour (col::dim);
            g.drawText (f >= 1000 ? juce::String (f / 1000) + "k" : juce::String (f),
                        juce::Rectangle<float> (x - 20, pf.getBottom() + 2, 40, 14), juce::Justification::centred);
        }
    };
    if (s.linearAxis)
        for (int f : linT)
            tick (f, true);
    else
        for (int f : logT)
            tick (f, f == 20 || f == 50 || f == 100 || f == 200 || f == 500 || f == 1000 || f == 2000 || f == 5000 || f == 10000 ||
                         f == 20000);
    for (int db = 0; db >= -100; db -= 20)
    {
        const float y = yFor ((float)db);
        g.setColour (col::edge.withAlpha (0.6f));
        g.drawHorizontalLine ((int)y, pf.getX(), pf.getRight());
        g.setColour (col::dim);
        g.drawText (juce::String (db), juce::Rectangle<float> (pf.getX() - 32, y - 7, 28, 14), juce::Justification::centredRight);
    }

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (plot.expanded (0, 1));
    const auto in = trace (s.input, true);
    g.setGradientFill ({ col::teal.withAlpha (0.42f), 0, pf.getY(), col::teal.withAlpha (0.04f), 0, pf.getBottom(), false });
    g.fillPath (in);
    g.setColour (col::teal);
    g.strokePath (trace (s.input, false), juce::PathStrokeType (1.3f));
    if (out.getToggleState())
    {
        g.setColour (col::text.withAlpha (0.75f));
        g.strokePath (trace (s.output, false), juce::PathStrokeType (1.0f));
    }
    if (hold.getToggleState())
    {
        g.setColour (col::petrolHi.withAlpha (0.8f));
        g.strokePath (trace (s.peakHold, false), juce::PathStrokeType (1.0f));
    }

    // Combined response of what the filters are doing right now
    const auto& meters = ctx.proc.engine.filters.meters;
    const double sr = ctx.sampleRate();
    juce::Path resp;
    bool any = false;

    struct F
    {
        rh::BellCoefs c;
    };

    std::array<F, rh::kMaxFilters> fs;
    int nf = 0;
    for (auto& m : meters)
        if (const float red = juce::jmax (m.red.load(), m.red2.load()); red > 0.05f)
            fs[(size_t)nf++].c = rh::BellCoefs::make (rh::BellCoefs::warp (m.freq, sr), juce::jmax (1.0f, m.q.load()), red);
    for (int x = plot.getX(); x <= plot.getRight(); x += 2)
    {
        double db = 0;
        const double f = hzFor ((float)x), w = rh::BellCoefs::warp (f, sr);
        for (int i = 0; i < nf; ++i)
        {
            const auto& c = fs[(size_t)i].c;
            const double a = c.g * c.g - w * w, b = c.g * w, n = a * a + b * b * (c.k + c.m) * (c.k + c.m), d = a * a + b * b * c.k * c.k;
            db -= 10 * std::log10 (juce::jmax (n, 1e-20) / juce::jmax (d, 1e-20));
        }
        const float y = yCut ((float)juce::jmin (db, 36.0));
        if (any)
            resp.lineTo ((float)x, y);
        else
        {
            resp.startNewSubPath ((float)x, y);
            any = true;
        }
    }
    g.setColour (col::amber.withAlpha (0.85f));
    g.strokePath (resp, juce::PathStrokeType (1.6f));

    // Detected resonances
    const bool hybrid = ctx.mode() == rh::OperatingMode::Hybrid;
    float lastX = -100;
    int labels = 0;
    std::array<const rh::ResonanceInfo*, rh::kMaxTracks> order{};
    int n = 0;
    const float thr = ctx.params.value (pid::confidence) * 0.01f;
    for (int i = 0; i < s.count; ++i)
        order[(size_t)n++] = &s.resonances[(size_t)i];
    std::sort (order.begin(), order.begin() + n, [] (auto* a, auto* b) { return a->freq < b->freq; });
    for (int i = 0; i < n; ++i)
    {
        const auto& r = *order[(size_t)i];
        const float x = xFor (r.freq), y = yFor (juce::jlimit (-105.0f, 0.0f, r.db)) - 7;
        const bool sure = r.confidence >= thr, sel = r.id == ctx.selectedResonance;
        g.setColour (classColour (r.cls).withAlpha (sure ? 1.0f : 0.35f));
        juce::Path t;
        const float z = sure ? 5.0f : 3.5f;
        t.addTriangle (x - z, y - z * 1.6f, x + z, y - z * 1.6f, x, y);
        if (hybrid && r.slot < 0)
            g.strokePath (t, juce::PathStrokeType (1.4f));
        else
            g.fillPath (t);
        if (sel)
        {
            g.drawVerticalLine ((int)x, y, pf.getBottom());
        }
        if (sure && x - lastX > 52 && labels < 16)
        {
            g.setFont (font (10.5f));
            g.drawText (r.freq >= 1000 ? juce::String (r.freq / 1000, 2) + "k" : juce::String (juce::roundToInt (r.freq)),
                        juce::Rectangle<float> (x - 25, y - 21, 50, 12), juce::Justification::centred);
            lastX = x;
            ++labels;
        }
    }
    // User filter nodes
    for (int i = 0; i < rh::kMaxFilters; ++i)
    {
        if (ctx.params.filterValue (i, FilterField::On) < 0.5f)
            continue;
        const float x = xFor (ctx.params.filterValue (i, FilterField::Freq)), y = yCut (ctx.params.filterValue (i, FilterField::Reduction));
        const bool sel = i == ctx.selectedFilter, byp = ctx.params.filterValue (i, FilterField::Bypass) > 0.5f;
        if (sel)
        {
            g.setColour (col::petrolHi.withAlpha (0.35f));
            g.drawVerticalLine ((int)x, y, pf.getBottom());
        }
        const juce::Rectangle<float> c (x - 9, y - 9, 18, 18);
        g.setColour (byp ? col::panelHi : sel ? col::petrolHi : col::petrol);
        g.fillEllipse (c);
        g.setColour (locked (i) ? col::amber : col::text);
        g.drawEllipse (c, sel ? 2.0f : 1.2f);
        g.setColour (sel && ! byp ? col::bg : col::text);
        g.setFont (font (10.5f, true));
        g.drawText (juce::String (i + 1), c, juce::Justification::centred);
    }
    if (cursor && plot.toFloat().contains (*cursor))
    {
        const double f = hzFor (cursor->x);
        const juce::String t = hz (f) + "   " + noteName (rh::noteFor (f)) + "   " +
                               juce::String (juce::jmap (cursor->y, pf.getY(), pf.getBottom(), 0.0f, -110.0f), 1) + " dB";
        const juce::Rectangle<float> b (pf.getX() + 6, pf.getBottom() - 24, 190, 18);
        g.setColour (col::panel.withAlpha (0.9f));
        g.fillRoundedRectangle (b, 3);
        g.setColour (col::text);
        g.setFont (font (12));
        g.drawText (t, b, juce::Justification::centred);
    }
    if (ctx.frozen)
    {
        g.setColour (col::petrolHi);
        g.setFont (font (12, true));
        g.drawText ("FROZEN", plot.reduced (8).removeFromTop (14), juce::Justification::right);
    }
}

int SpectrumView::nodeAt (juce::Point<float> p) const
{
    int best = -1;
    float d = 14;
    for (int i = 0; i < rh::kMaxFilters; ++i)
        if (ctx.params.filterValue (i, FilterField::On) > 0.5f)
            if (const float e = p.getDistanceFrom (
                    { xFor (ctx.params.filterValue (i, FilterField::Freq)), yCut (ctx.params.filterValue (i, FilterField::Reduction)) });
                e < d)
            {
                d = e;
                best = i;
            }
    return best;
}

void SpectrumView::mouseMove (const juce::MouseEvent& e)
{
    cursor = e.position;
    setMouseCursor (nodeAt (e.position) >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void SpectrumView::mouseDown (const juce::MouseEvent& e)
{
    const int n = nodeAt (e.position);
    if (n >= 0)
    {
        ctx.selectFilter (n);
        if (e.mods.isPopupMenu())
        {
            nodeMenu (n);
            return;
        }
        if (! locked (n))
        {
            dragging = n;
            ctx.proc.undo.beginNewTransaction ("Move filter");
            for (auto f : { FilterField::Freq, FilterField::Reduction })
                ctx.params.param (ParameterManager::filterId (n, f)).beginChangeGesture();
        }
        return;
    }
    ctx.selectedResonance = 0;
    float d = 10;
    for (int i = 0; i < ctx.snap.count; ++i)
    {
        auto& r = ctx.snap.resonances[(size_t)i];
        if (const float x = std::abs (xFor (r.freq) - e.position.x); x < d)
        {
            d = x;
            ctx.selectedResonance = r.id;
        }
    }
}

void SpectrumView::mouseDrag (const juce::MouseEvent& e)
{
    cursor = e.position;
    if (dragging < 0)
        return;
    if (! e.mods.isAltDown())
        ctx.params.setFilter (dragging, FilterField::Freq, (float)hzFor (e.position.x), false);
    if (! e.mods.isShiftDown())
        ctx.params.setFilter (dragging, FilterField::Reduction, (float)cutFor (e.position.y), false);
}

void SpectrumView::endDrag()
{
    if (dragging >= 0)
        for (auto f : { FilterField::Freq, FilterField::Reduction })
            ctx.params.param (ParameterManager::filterId (dragging, f)).endChangeGesture();
    dragging = -1;
}

void SpectrumView::mouseDoubleClick (const juce::MouseEvent& e)
{
    endDrag();
    if (! plot.contains (e.getPosition()))
        return;
    ctx.proc.undo.beginNewTransaction ("Edit filters");
    if (const int n = nodeAt (e.position); n >= 0)
    {
        ctx.params.removeFilter (n);
        return;
    }
    if (const int i =
            ctx.params.createFilter (hzFor (e.position.x), 8, juce::jmax (1.0, cutFor (e.position.y)), rh::FilterMode::Static, -30);
        i >= 0)
        ctx.selectFilter (i);
}

void SpectrumView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    int n = nodeAt (e.position);
    if (n < 0)
        n = ctx.selectedFilter;
    if (ctx.params.filterValue (n, FilterField::On) < 0.5f || locked (n))
        return;
    ctx.params.setFilter (n, FilterField::Q,
                          juce::jlimit (1.0f, 100.0f, ctx.params.filterValue (n, FilterField::Q) * std::exp (w.deltaY * 0.8f)));
}

void SpectrumView::nodeMenu (int n)
{
    juce::PopupMenu m, modes;
    auto* p = &ctx.params;
    const auto v = [p, n] (FilterField f)
    {
        return p->filterValue (n, f);
    };
    const bool lock = locked (n);
    const char* names[]{ "Static", "Dynamic", "Tracking" };
    for (int i = 0; i < 3; ++i)
        modes.addItem (names[i], ! lock, (int)v (FilterField::Mode) == i, [p, n, i] { p->setFilter (n, FilterField::Mode, (float)i); });
    m.addSectionHeader ("Filter " + juce::String (n + 1));
    m.addSubMenu ("Mode", modes);
    for (auto [f, t] : { std::pair{ FilterField::Bypass, "Bypass" }, { FilterField::Lock, "Lock" }, { FilterField::Tracking, "Tracking" } })
        m.addItem (t, f == FilterField::Lock || ! lock, v (f) > 0.5f,
                   [p, n, f, on = v (f) > 0.5f] { p->setFilter (n, f, on ? 0.0f : 1.0f); });
    m.addSeparator();
    m.addItem ("Delete", ! lock, false, [p, n] { p->removeFilter (n); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}
