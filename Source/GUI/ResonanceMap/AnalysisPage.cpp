#include "AnalysisPage.h"
using namespace ui;

AnalysisPage::AnalysisPage (EditorContext& c) : ctx (c)
{
    image.clear (image.getBounds(), col::well);
}

void AnalysisPage::refresh()
{
    const auto& s = ctx.snap;
    if (++tick % 15 == 1)
        memory = ctx.proc.engine.analysis.memory.copy();
    if (s.linearAxis != lastLinear)
    {
        image.clear (image.getBounds(), col::well);
        lastLinear = s.linearAxis;
    }
    if (s.frame != lastFrame && ! ctx.frozen)
    {
        lastFrame = s.frame;
        juce::Image::BitmapData px (image, 0, row, image.getWidth(), 1, juce::Image::BitmapData::writeOnly);
        for (int i = 0; i < image.getWidth(); ++i)
        {
            const float t = juce::jlimit (0.0f, 1.0f, (s.input[(size_t)i] + 100) / 90);
            px.setPixelColour (i, 0,
                               t < 0.6f ? col::well.interpolatedWith (col::petrol, t / 0.6f)
                                        : col::petrol.interpolatedWith (juce::Colour (0xffb8fff4), (t - 0.6f) / 0.4f));
        }
        for (int k = 0; k < s.count; ++k)
        {
            const auto& r = s.resonances[(size_t)k];
            if (r.confidence < 0.45f || r.cls == rh::ResonanceClass::Transient)
                continue;
            const double t = s.linearAxis ? (r.freq - rh::kMinFreq) / (rh::kMaxFreq - rh::kMinFreq)
                                          : std::log (r.freq / rh::kMinFreq) / std::log (rh::kMaxFreq / rh::kMinFreq);
            px.setPixelColour (juce::jlimit (0, image.getWidth() - 1, juce::roundToInt (t * (image.getWidth() - 1))), 0,
                               classColour (r.cls));
        }
        row = (row + 1) % image.getHeight();
    }
    repaint();
}

void AnalysisPage::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (12, 6);
    auto top = r.removeFromTop (430);
    r.removeFromTop (8);
    auto left = r.removeFromLeft (850);
    r.removeFromLeft (8);
    panel (g, top, "SPECTRAL HISTORY   newest at the top, resonance trajectories in amber");
    auto p = top.reduced (10).withTrimmedTop (18).withTrimmedBottom (16);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    const int h = image.getHeight(), rowH = p.getHeight();
    { // ring buffer: newest line is row-1, drawn upside down in two pieces
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (p);
        const float sy = (float)rowH / (float)h, sx = (float)p.getWidth() / (float)image.getWidth();
        for (int k = 0; k < 2; ++k)
            g.drawImageTransformed (
                image, juce::AffineTransform::scale (sx, -sy).translated ((float)p.getX(), (float)p.getY() + (float)(row + k * h) * sy));
    }
    g.setFont (font (11));
    g.setColour (col::dim);
    for (int f : { 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 })
    {
        const double t = ctx.snap.linearAxis ? (f - 20.0) / 19980.0 : std::log (f / 20.0) / std::log (1000.0);
        g.drawText (f >= 1000 ? juce::String (f / 1000) + "k" : juce::String (f), p.getX() + (int)(t * p.getWidth()) - 20,
                    p.getBottom() + 3, 40, 12, juce::Justification::centred);
    }
    paintKeyboard (g, left);

    panel (g, r, "DETECTED PITCHES");
    auto t = r.reduced (12).withTrimmedTop (20);
    const auto& ps = ctx.snap.pitches;
    if (ps.count == 0)
    {
        g.setColour (col::dim);
        g.setFont (font (13));
        g.drawFittedText ("No pitch with sufficient confidence", t.removeFromTop (20), juce::Justification::left, 1);
    }
    for (int i = 0; i < ps.count; ++i)
    {
        const auto& q = ps.p[(size_t)i];
        auto line = t.removeFromTop (30);
        const int n = rh::noteFor (q.hz);
        g.setColour (col::text);
        g.setFont (font (17, true));
        g.drawText (noteName (n), line.removeFromLeft (52), juce::Justification::centredLeft);
        g.setColour (col::metal);
        g.setFont (font (13));
        g.drawText (hz (q.hz) + "   " + juce::String ((int)std::lround (rh::centsBetween (q.hz, rh::noteHz (n)))) + " ct",
                    line.removeFromLeft (140), juce::Justification::centredLeft);
        const auto b = line.reduced (0, 11).toFloat();
        g.setColour (col::well);
        g.fillRect (b);
        g.setColour (col::petrolHi);
        g.fillRect (b.withWidth (b.getWidth() * (float)q.confidence));
    }
}

void AnalysisPage::paintKeyboard (juce::Graphics& g, juce::Rectangle<int> area)
{
    panel (g, area, "NOTE-AWARE RESONANCE MAP   learned resonances and the notes that excite them");
    auto r = area.reduced (12).withTrimmedTop (22);
    auto keys = r.removeFromBottom (64);
    constexpr int lo = 24, hi = 108;
    const float w = (float)keys.getWidth() / (hi - lo + 1);
    auto x = [&] (double midi)
    {
        return (float)keys.getX() + ((float)midi - lo + 0.5f) * w;
    };
    std::array<float, 128> lit{};
    for (int i = 0; i < ctx.snap.pitches.count; ++i)
        if (const int n = rh::noteFor (ctx.snap.pitches.p[(size_t)i].hz); n >= 0)
            lit[(size_t)n] = (float)ctx.snap.pitches.p[(size_t)i].confidence;
    for (int n = lo; n <= hi; ++n)
    {
        const bool black = juce::MidiMessage::isMidiNoteBlack (n);
        juce::Rectangle<float> k (x (n) - w / 2 + 0.5f, (float)keys.getY(), w - 1, (float)keys.getHeight() * (black ? 0.62f : 1.0f));
        g.setColour ((black ? juce::Colour (0xff30363b) : juce::Colour (0xffc4cacf)).interpolatedWith (col::teal, lit[(size_t)n]));
        g.fillRect (k);
        if (n % 12 == 0)
        {
            g.setColour (col::bg);
            g.setFont (font (9.5f, true));
            g.drawText (noteName (n), juce::Rectangle<float> (k.getX() - 6, k.getBottom() - 13, w + 12, 11), juce::Justification::centred);
        }
    }
    if (memory.empty())
    {
        g.setColour (col::dim);
        g.setFont (font (13));
        g.drawText ("Run a learn session on the Memory page to fill this map.", r, juce::Justification::centred);
        return;
    }
    for (const auto& e : memory)
    {
        const double m = 69 + 12 * std::log2 (e.freq / 440);
        if (m < lo || m > hi)
            continue;
        const float y = juce::jmap ((float)juce::jlimit (0.0, 18.0, e.suggestedReduction), 0.0f, 18.0f, (float)r.getBottom() - 16,
                                    (float)r.getY() + 14);
        if (const int n = e.topNote(); n >= lo && n <= hi)
        {
            g.setColour (col::petrolHi.withAlpha (0.6f));
            g.drawLine (x (m), y, x (n), (float)keys.getY(), 1);
        }
        g.setColour (e.approval == rh::Approval::Ignored ? col::dim : classColour (e.cls));
        g.fillEllipse (x (m) - 4, y - 4, 8, 8);
        g.setFont (font (10.5f));
        g.drawText (hz (e.freq), juce::Rectangle<float> (x (m) - 35, y - 18, 70, 12), juce::Justification::centred);
    }
}
