#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{
namespace col
{
inline const juce::Colour bg{ 0xff14171a }, panel{ 0xff1d2125 }, panelHi{ 0xff282d32 }, edge{ 0xff353c42 }, well{ 0xff0f1214 },
    metal{ 0xffb4bcc2 }, text{ 0xffe1e6ea }, dim{ 0xff8d98a0 }, petrol{ 0xff1f6f82 }, petrolHi{ 0xff4fa9bf }, teal{ 0xff3cc8b8 },
    amber{ 0xfff2a83b }, red{ 0xffe2604f };
}

juce::Font font (float size, bool bold = false);
/** Flat graphite panel with an optional engraved title. */
void panel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title = {});

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;

    juce::Font getComboBoxFont (juce::ComboBox& b) override { return font (juce::jmin (13.0f, (float)b.getHeight() * 0.62f)); }

    juce::Font getPopupMenuFont () override { return font (14); }

    juce::Font getLabelFont (juce::Label&) override { return font (12.5f); }

    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override
    {
        l.setBounds (6, 0, b.getWidth() - 22, b.getHeight());
        l.setFont (getComboBoxFont (b));
    }

    void drawTableHeaderBackground (juce::Graphics& g, juce::TableHeaderComponent& h) override
    {
        g.fillAll (col::panelHi);
        g.setColour (col::edge);
        g.fillRect (0, h.getHeight() - 1, h.getWidth(), 1);
    }

    void drawTableHeaderColumn (juce::Graphics&, juce::TableHeaderComponent&, const juce::String&, int, int, int, bool, bool, int) override;
};

/** Rotary control with caption and value, bound to a parameter. The binding can be changed at run time. */
class Knob : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Knob (const juce::String& caption, juce::Colour accent = col::teal);
    void attach (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void resized () override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;

private:
    juce::String caption;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

/** Mutually exclusive buttons bound to a choice parameter. */
class Segmented : public juce::Component
{
public:
    Segmented (juce::AudioProcessorValueTreeState&, const juce::String& id, juce::StringArray names, bool vertical = false);
    void resized () override;

private:
    juce::OwnedArray<juce::TextButton> buttons;
    bool vertical;
    juce::ParameterAttachment att;
};

/** Choice parameter as drop-down; items come from the parameter itself. */
class Choice : public juce::ComboBox
{
public:
    void attach (juce::AudioProcessorValueTreeState&, const juce::String& id);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

juce::TextButton& style (juce::TextButton&, juce::Colour on = col::petrol);
juce::String hz (double f);
juce::String noteName (int midi);
/** Asynchronous single-line prompt. */
void askName (juce::Component* parent, const juce::String& title, const juce::String& initial, std::function<void (juce::String)>);
void showError (juce::Component* parent, const juce::Result&);
}
