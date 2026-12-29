#include "FilterMatrix.h"
using namespace ui;
using APVTS = juce::AudioProcessorValueTreeState;
static constexpr int kX[]{ 0, 34, 84, 134, 184, 320, 420, 540, 640, 740, 850, 950, 1010, 1100 }; // column starts
static const char* const kHead[]{ "#",      "ON",      "BYPASS",    "LOCK", "FREQUENCY", "Q",       "REDUCTION",
                                  "ATTACK", "RELEASE", "THRESHOLD", "MODE", "TRACK",     "CHANNEL", "NOW" };

struct FilterMatrix::Row
{
    Row (EditorContext& c, juce::Component& p, int i) : index (i)
    {
        auto id = [i] (FilterField f)
        {
            return ParameterManager::filterId (i, f);
        };
        int k = 0;
        for (auto f : { FilterField::On, FilterField::Bypass, FilterField::Lock, FilterField::Tracking })
        {
            auto* b = &toggles[(size_t)k];
            p.addAndMakeVisible (*b);
            ba[(size_t)k++] = std::make_unique<APVTS::ButtonAttachment> (c.apvts, id (f), *b);
        }
        k = 0;
        for (auto f : { FilterField::Freq, FilterField::Q, FilterField::Reduction, FilterField::Attack, FilterField::Release,
                        FilterField::Threshold })
        {
            auto& s = sliders[(size_t)k];
            s.setSliderStyle (juce::Slider::LinearBar);
            s.setColour (juce::Slider::trackColourId, col::petrol);
            p.addAndMakeVisible (s);
            sa[(size_t)k++] = std::make_unique<APVTS::SliderAttachment> (c.apvts, id (f), s);
        }
        mode.attach (c.apvts, id (FilterField::Mode));
        channel.attach (c.apvts, id (FilterField::Channel));
        p.addAndMakeVisible (mode);
        p.addAndMakeVisible (channel);
    }

    void layout (int x0, int y, int h)
    {
        auto cell = [&] (int c, int pad = 3)
        {
            return juce::Rectangle<int> (x0 + kX[c], y + 1, kX[c + 1] - kX[c] - pad, h - 2);
        };
        toggles[0].setBounds (cell (1));
        toggles[1].setBounds (cell (2));
        toggles[2].setBounds (cell (3));
        toggles[3].setBounds (cell (11));
        for (int i = 0; i < 6; ++i)
            sliders[(size_t)i].setBounds (cell (4 + i));
        mode.setBounds (cell (10));
        channel.setBounds (cell (12));
    }

    void update (ParameterManager& p)
    {
        const bool on = p.filterValue (index, FilterField::On) > 0.5f, lk = p.filterValue (index, FilterField::Lock) > 0.5f,
                   dyn = p.filterValue (index, FilterField::Mode) > 0.5f;
        toggles[0].setEnabled (! lk);
        toggles[1].setEnabled (on && ! lk);
        toggles[2].setEnabled (on);
        toggles[3].setEnabled (on && ! lk);
        for (int i = 0; i < 6; ++i)
        {
            auto& s = sliders[(size_t)i];
            const bool e = on && ! lk && (i < 3 || dyn);
            s.setEnabled (e);
            s.setAlpha (e ? 1.0f : 0.45f);
        }
        for (auto* c : { &mode, &channel })
        {
            c->setEnabled (on && ! lk);
            c->setAlpha (on ? 1.0f : 0.45f);
        }
    }

    int index;
    std::array<juce::ToggleButton, 4> toggles;
    std::array<juce::Slider, 6> sliders;
    Choice mode, channel;
    std::array<std::unique_ptr<APVTS::ButtonAttachment>, 4> ba;
    std::array<std::unique_ptr<APVTS::SliderAttachment>, 6> sa;
};

FilterMatrix::FilterMatrix (EditorContext& c) : ctx (c)
{
    for (int i = 0; i < rh::kMaxFilters; ++i)
        rows.add (new Row (c, *this, i));
    refresh();
}

FilterMatrix::~FilterMatrix() = default;

void FilterMatrix::resized()
{
    for (int i = 0; i < rows.size(); ++i)
        rows[i]->layout (22, 34 + i * 21, 21);
}

void FilterMatrix::refresh()
{
    for (auto* r : rows)
        r->update (ctx.params);
    repaint (getLocalBounds().removeFromRight (100));
}

void FilterMatrix::paint (juce::Graphics& g)
{
    panel (g, getLocalBounds().reduced (12, 6));
    g.setFont (font (11, true));
    g.setColour (col::dim);
    for (int c = 0; c < 14; ++c)
        g.drawText (kHead[c], 22 + kX[c], 14, 90, 16, juce::Justification::centredLeft);
    for (int i = 0; i < rh::kMaxFilters; ++i)
    {
        const int y = 34 + i * 21;
        const auto& m = ctx.proc.engine.filters.meters[(size_t)i];
        g.setFont (font (12, true));
        g.setColour (m.owner == 0 ? col::dim : col::text);
        g.drawText (juce::String (i + 1), 22, y, 28, 21, juce::Justification::centredLeft);
        if (m.owner == 0)
            continue;
        g.setColour (m.owner == 1 ? col::amber : col::petrolHi);
        g.setFont (font (11.5f));
        g.drawText (juce::String (-juce::jmax (m.red.load(), m.red2.load()), 1) + (m.owner == 1 ? "  auto" : ""), 22 + kX[13], y, 60, 21,
                    juce::Justification::centredLeft);
    }
}
