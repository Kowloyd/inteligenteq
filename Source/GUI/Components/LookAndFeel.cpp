#include "LookAndFeel.h"

namespace ui
{
juce::Font font (float size, bool bold)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

void panel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    const auto f = r.toFloat();
    g.setGradientFill ({ col::panelHi.withMultipliedBrightness (0.92f), f.getX(), f.getY(), col::panel, f.getX(), f.getY() + 60, false });
    g.fillRoundedRectangle (f, 4);
    g.setColour (col::edge);
    g.drawRoundedRectangle (f.reduced (0.5f), 4, 1);
    if (title.isNotEmpty())
    {
        g.setColour (col::dim);
        g.setFont (font (11, true));
        g.drawText (title, r.reduced (10, 6).removeFromTop (14), juce::Justification::left);
    }
}

LookAndFeel::LookAndFeel()
{
    setColourScheme ({ col::bg, col::well, col::panelHi, col::edge, col::text, col::petrol, col::text, col::petrol, col::text });
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TableListBox::backgroundColourId, col::well);
    setColour (juce::ListBox::backgroundColourId, col::well);
    setColour (juce::TooltipWindow::backgroundColourId, col::panelHi);
    setColour (juce::TooltipWindow::textColourId, col::text);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) / 2, a = a0 + pos * (a1 - a0);
    const auto c = b.getCentre();
    juce::Path track, val;
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedAlpha (s.isEnabled() ? 1.0f : 0.3f);
    track.addCentredArc (c.x, c.y, r - 1, r - 1, 0, a0, a1, true);
    g.setColour (col::well);
    g.strokePath (track, juce::PathStrokeType (3.5f));
    val.addCentredArc (c.x, c.y, r - 1, r - 1, 0, a0, a, true);
    g.setColour (accent);
    g.strokePath (val, juce::PathStrokeType (3.0f));
    const float k = r - 6;
    g.setGradientFill ({ juce::Colour (0xff4a5259), c.x, c.y - k, juce::Colour (0xff262b30), c.x, c.y + k, false });
    g.fillEllipse (c.x - k, c.y - k, 2 * k, 2 * k);
    g.setColour (juce::Colour (0xff5d666d));
    g.drawEllipse (c.x - k, c.y - k, 2 * k, 2 * k, 1);
    juce::Path p;
    p.addRoundedRectangle (-1.25f, -k + 2, 2.5f, k * 0.5f, 1);
    g.setColour (s.isEnabled() ? col::text : col::dim);
    g.fillPath (p, juce::AffineTransform::rotation (a).translated (c));
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle st,
                                    juce::Slider& s)
{
    const auto r = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto accent = s.findColour (juce::Slider::trackColourId).withMultipliedAlpha (s.isEnabled() ? 1.0f : 0.35f);
    if (st == juce::Slider::LinearBar)
    {
        g.setColour (col::well);
        g.fillRoundedRectangle (r, 2);
        g.setColour (accent.withMultipliedAlpha (0.55f));
        g.fillRoundedRectangle (r.withRight (juce::jmax (r.getX() + 1, pos)), 2);
        return;
    }
    const auto line = r.withSizeKeepingCentre (r.getWidth(), 3);
    g.setColour (col::well);
    g.fillRoundedRectangle (line, 1.5f);
    g.setColour (accent);
    g.fillRoundedRectangle (line.withRight (pos), 1.5f);
    g.setColour (col::metal);
    g.fillRoundedRectangle (pos - 3, r.getCentreY() - 7, 6, 14, 2);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto c = on ? b.findColour (juce::TextButton::buttonOnColourId) : col::panelHi;
    if (over)
        c = c.brighter (0.12f);
    if (down)
        c = c.darker (0.2f);
    if (! b.isEnabled())
        c = c.withMultipliedAlpha (0.4f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 3);
    g.setColour (on ? c.brighter (0.3f) : col::edge);
    g.drawRoundedRectangle (r, 3, 1);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool on = b.getToggleState();
    const auto fill = b.findColour (juce::TextButton::buttonOnColourId);
    g.setColour (
        (on ? (fill.getPerceivedBrightness() > 0.6f ? col::bg : col::text) : col::metal).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.setFont (font (juce::jmin (12.5f, (float)b.getHeight() * 0.6f), on));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 0), juce::Justification::centred, 1, 0.8f);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const float h = 14, y = ((float)b.getHeight() - h) / 2;
    const bool on = b.getToggleState();
    juce::Rectangle<float> r (1, y, 26, h);
    if (b.getButtonText().isEmpty())
        r.setX (((float)b.getWidth() - 26) / 2);
    g.setColour (on ? col::petrol.brighter (over ? 0.2f : 0.0f) : col::well);
    g.fillRoundedRectangle (r, 7);
    g.setColour (on ? col::petrolHi : col::edge);
    g.drawRoundedRectangle (r, 7, 1);
    g.setColour (on ? col::text : col::dim);
    g.fillEllipse (on ? r.getRight() - 12 : r.getX() + 2, y + 2, 10, 10);
    g.setColour (col::text.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.setFont (font (13));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (34), juce::Justification::centredLeft, 1);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b)
{
    const auto r = juce::Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (col::well);
    g.fillRoundedRectangle (r, 3);
    g.setColour (b.hasKeyboardFocus (true) ? col::petrolHi : col::edge);
    g.drawRoundedRectangle (r, 3, 1);
    juce::Path p;
    const float x = (float)w - 12, y = (float)h / 2;
    p.addTriangle (x - 4, y - 2, x + 4, y - 2, x, y + 3);
    g.setColour (col::metal);
    g.fillPath (p);
}

void LookAndFeel::drawTableHeaderColumn (juce::Graphics& g, juce::TableHeaderComponent&, const juce::String& n, int, int w, int h, bool,
                                         bool, int)
{
    g.setColour (col::dim);
    g.setFont (font (11, true));
    g.drawFittedText (n, juce::Rectangle<int> (w, h).reduced (5, 0), juce::Justification::centredLeft, 1);
}

Knob::Knob (const juce::String& c, juce::Colour accent) : caption (c)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    addAndMakeVisible (slider);
    slider.setTitle (c);
}

void Knob::attach (juce::AudioProcessorValueTreeState& s, const juce::String& id)
{
    att.reset();
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    auto* p = s.getParameter (id);
    slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

void Knob::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedTop (15));
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, getWidth(), 16);
}

void Knob::paint (juce::Graphics& g)
{
    g.setColour (isEnabled() ? col::dim : col::dim.withAlpha (0.4f));
    g.setFont (font (11, true));
    g.drawFittedText (caption, getLocalBounds().removeFromTop (14), juce::Justification::centred, 1, 0.8f);
}

Segmented::Segmented (juce::AudioProcessorValueTreeState& s, const juce::String& id, juce::StringArray names, bool v)
    : vertical (v), att (
                        *s.getParameter (id),
                        [this] (float x)
                        {
                            for (int i = 0; i < buttons.size(); ++i)
                                buttons[i]->setToggleState (i == juce::roundToInt (x), juce::dontSendNotification);
                        },
                        s.undoManager)
{
    for (int i = 0; i < names.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (names[i]));
        style (*b);
        b->onClick = [this, i]
        {
            att.setValueAsCompleteGesture ((float)i);
        };
        addAndMakeVisible (b);
    }
    att.sendInitialUpdate();
}

void Segmented::resized()
{
    auto r = getLocalBounds();
    const int n = buttons.size();
    for (int i = 0; i < n; ++i)
        buttons[i]->setBounds (
            (vertical ? r.removeFromTop (r.getHeight() / (n - i)) : r.removeFromLeft (r.getWidth() / (n - i))).reduced (1));
}

void Choice::attach (juce::AudioProcessorValueTreeState& s, const juce::String& id)
{
    att.reset();
    if (getNumItems() == 0)
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id)))
            addItemList (c->choices, 1);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, id, *this);
}

juce::TextButton& style (juce::TextButton& b, juce::Colour on)
{
    b.setColour (juce::TextButton::buttonOnColourId, on);
    return b;
}

juce::String hz (double f)
{
    return f >= 1000 ? juce::String (f / 1000, 2) + " kHz" : juce::String (f, 1) + " Hz";
}

juce::String noteName (int m)
{
    return m < 0 ? juce::String ("-") : juce::MidiMessage::getMidiNoteName (m, true, true, 4);
}

void askName (juce::Component* parent, const juce::String& title, const juce::String& initial, std::function<void (juce::String)> fn)
{
    auto* w = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon, parent);
    w->addTextEditor ("name", initial);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true,
                        juce::ModalCallbackFunction::create (
                            [w, fn = std::move (fn), safe = juce::Component::SafePointer<juce::Component> (parent)] (int r)
                            {
                                if (r == 1 && safe != nullptr)
                                    fn (w->getTextEditorContents ("name").trim());
                            }),
                        true);
}

void showError (juce::Component* parent, const juce::Result& r)
{
    if (r.failed())
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle ("Resonance Hunter")
                                          .withMessage (r.getErrorMessage())
                                          .withButton ("OK")
                                          .withAssociatedComponent (parent),
                                      nullptr);
}
}
