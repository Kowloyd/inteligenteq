#include "MeterPanel.h"
using namespace ui;

MeterPanel::MeterPanel (EditorContext& c)
    : ctx (c), monitor (c.apvts, pid::monitor, { "PROCESSED", "REMOVED", "DIFFERENCE", "INPUT", "OUTPUT" }, true)
{
    in.attach (c.apvts, pid::inputGain);
    out.attach (c.apvts, pid::outputGain);
    mix.attach (c.apvts, pid::mix);
    boost.attach (c.apvts, pid::deltaGain);
    for (auto* x : std::initializer_list<juce::Component*>{ &in, &out, &mix, &boost, &monitor })
        addAndMakeVisible (x);
}

void MeterPanel::resized()
{
    auto r = getLocalBounds().reduced (8);
    r.removeFromTop (16);
    auto m = r.removeFromBottom (120);
    r.removeFromBottom (22);
    monitor.setBounds (m);
    auto k2 = r.removeFromBottom (74);
    r.removeFromBottom (4);
    auto k1 = r.removeFromBottom (74);
    r.removeFromBottom (6);
    const int w = k1.getWidth() / 2;
    in.setBounds (k1.removeFromLeft (w));
    out.setBounds (k1);
    mix.setBounds (k2.removeFromLeft (w));
    boost.setBounds (k2);
    corr = r.removeFromBottom (34);
    r.removeFromBottom (4);
    meters = r;
}

void MeterPanel::paint (juce::Graphics& g)
{
    panel (g, getLocalBounds(), "MONITORING");
    auto& e = ctx.proc.engine;
    const bool st = ctx.proc.getTotalNumOutputChannels() > 1;
    auto m = meters;
    auto labels = m.removeFromBottom (14), nums = m.removeFromBottom (14);
    auto bar = [&] (float x, float w, float peak, float rms)
    {
        const juce::Rectangle<float> b (x, (float)m.getY(), w, (float)m.getHeight());
        g.setColour (col::well);
        g.fillRect (b);
        auto h = [&] (float db)
        {
            return b.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 60) / 60);
        };
        g.setColour (peak > -0.1f ? col::red : col::petrol);
        g.fillRect (b.withTop (b.getBottom() - h (peak)));
        g.setColour (col::teal);
        g.fillRect (b.withTop (b.getBottom() - h (rms)).reduced (w * 0.2f, 0));
    };
    const float x0 = (float)m.getX() + 4;
    const float step = ((float)m.getWidth() - 8) / 3;
    g.setFont (font (11));
    for (int k = 0; k < 2; ++k)
    {
        auto& mt = k ? e.outMeter : e.inMeter;
        const float x = x0 + step * (float)(k * 2);
        const float w = st ? 13.0f : 28.0f;
        bar (x, w, mt[0].peakDb, mt[0].rmsDb);
        if (st)
            bar (x + 15, w, mt[1].peakDb, mt[1].rmsDb);
        const float pk = st ? juce::jmax (mt[0].peakDb.load(), mt[1].peakDb.load()) : mt[0].peakDb.load();
        g.setColour (col::text);
        g.drawText (pk < -99 ? juce::String ("-inf") : juce::String (pk, 1), (int)x - 6, nums.getY(), 42, 14, juce::Justification::centred);
        g.setColour (col::dim);
        g.drawText (k ? "OUT" : "IN", (int)x - 6, labels.getY(), 42, 14, juce::Justification::centred);
    }
    const float gr = e.filters.totalReduction;
    const juce::Rectangle<float> gb (x0 + step + 4, (float)m.getY(), 20, (float)m.getHeight());
    g.setColour (col::well);
    g.fillRect (gb);
    g.setColour (col::amber);
    g.fillRect (gb.withHeight (gb.getHeight() * juce::jlimit (0.0f, 1.0f, gr / 60)));
    g.setColour (col::text);
    g.drawText (juce::String (-gr, 1), (int)gb.getX() - 11, nums.getY(), 42, 14, juce::Justification::centred);
    g.setColour (col::dim);
    g.drawText ("GR", (int)gb.getX() - 11, labels.getY(), 42, 14, juce::Justification::centred);
    auto c = corr;
    auto t = c.removeFromTop (14);
    g.drawText ("CORRELATION", t, juce::Justification::left);
    const float v = e.stereo.correlation;
    g.setColour (col::text);
    g.drawText (juce::String (v, 2), t, juce::Justification::right);
    const auto cb = c.withSizeKeepingCentre (c.getWidth(), 8).toFloat();
    g.setColour (col::well);
    g.fillRect (cb);
    g.setColour (v < 0 ? col::red : col::teal);
    const float mid = cb.getCentreX(), p = mid + v * cb.getWidth() / 2;
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (mid, p), cb.getY(), juce::jmax (mid, p), cb.getBottom()));
    g.setColour (col::dim);
    g.drawVerticalLine ((int)mid, cb.getY() - 2, cb.getBottom() + 2);
    g.setFont (font (11, true));
    g.drawText ("LISTEN", monitor.getX(), monitor.getY() - 16, 100, 14, juce::Justification::left);
}
