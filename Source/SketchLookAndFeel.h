#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace sk
{
    inline const juce::Colour bg        { 0xff0a0b0e };
    inline const juce::Colour panel     { 0xff14171c };
    inline const juce::Colour panelAlt  { 0xff101318 };
    inline const juce::Colour border    { 0xff242830 };
    inline const juce::Colour borderHi  { 0xff333944 };
    inline const juce::Colour text      { 0xffcfd4db };
    inline const juce::Colour dim       { 0xff6e7683 };
    inline const juce::Colour accent    { 0xffe5a13c };
    inline const juce::Colour second    { 0xff5ac8d8 };

    void drawTracked (juce::Graphics& g, const juce::String& text, juce::Font font,
                      juce::Colour colour, juce::Rectangle<float> area,
                      juce::Justification just, float tracking);
}

//==============================================================================
class SketchLAF : public juce::LookAndFeel_V4
{
public:
    SketchLAF();

    static juce::Colour accentOf (const juce::Slider& s);

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;

    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool isMouseOverButton, bool isButtonDown) override;

    void drawButtonText (juce::Graphics&, juce::TextButton&,
                         bool isMouseOverButton, bool isButtonDown) override;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
};

//==============================================================================
/** Rotary knob with a tracked uppercase caption and a formatted read-out. */
class LabelledKnob : public juce::Component
{
public:
    LabelledKnob (const juce::String& name, juce::Colour accentColour,
                  bool bipolar = false, std::function<juce::String (double)> formatter = {});

    void resized() override;
    void paint (juce::Graphics&) override;

    juce::Slider slider;
    std::function<juce::String (double)> valueFormat;

private:
    juce::String label;
    juce::Colour accentColour;
    bool bipolar;
};
