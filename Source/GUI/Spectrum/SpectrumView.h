#pragma once
#include "../MainWindow/EditorContext.h"

/** Live spectrum with resonance markers and draggable filter nodes.
    Double-click: create or remove a filter. Drag: frequency and depth. Wheel: Q. Right-click: menu. */
class SpectrumView : public juce::Component, public Refreshable, public juce::SettableTooltipClient
{
public:
    explicit SpectrumView (EditorContext&);

    ~SpectrumView() override { endDrag(); }

    void paint (juce::Graphics&) override;
    void resized () override;
    void refresh () override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

    void mouseUp (const juce::MouseEvent&) override { endDrag(); }

    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    void mouseExit (const juce::MouseEvent&) override { cursor = {}; }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    float xFor (double hz) const;
    double hzFor (float x) const;

    float yFor (float db) const { return juce::jmap (db, 0.0f, -110.0f, (float)plot.getY(), (float)plot.getBottom()); }

    float yCut (float red) const { return (float)plot.getY() + 24 + red / 18.0f * (float)plot.getHeight() * 0.5f; }

    double cutFor (float y) const { return juce::jlimit (0.0, 18.0, (y - (double)plot.getY() - 24) / (plot.getHeight() * 0.5) * 18.0); }

    int nodeAt (juce::Point<float>) const;
    void nodeMenu (int);
    void endDrag ();

    bool locked (int i) const { return ctx.params.filterValue (i, FilterField::Lock) > 0.5f; }

    juce::Path trace (const std::array<float, rh::kDisplayPoints>&, bool close) const;

    EditorContext& ctx;
    juce::Rectangle<int> plot;
    std::optional<juce::Point<float>> cursor;
    int dragging = -1;
    juce::TextButton freeze{ "FREEZE" }, axis{ "LINEAR" }, hold{ "PEAK HOLD" }, out{ "OUTPUT" };
    juce::ComboBox fft;
};
