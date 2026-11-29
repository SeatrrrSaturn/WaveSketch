#include "SketchLookAndFeel.h"

//==============================================================================
namespace
{
    juce::Font uiFont (float height, bool bold = false)
    {
        auto options = juce::FontOptions{}.withHeight (height);
        if (bold)
            options = options.withStyle ("Bold");
        return juce::Font (options);
    }
}

void sk::drawTracked (juce::Graphics& g, const juce::String& text, juce::Font font,
                      juce::Colour colour, juce::Rectangle<float> area,
                      juce::Justification just, float tracking)
{
    g.setFont (font);
    g.setColour (colour);

    const float w = font.getStringWidthFloat (text)
                  + tracking * (float) juce::jmax (0, text.length() - 1);

    float x = area.getX();
    if (just.testFlags (juce::Justification::horizontallyCentred))
        x = area.getCentreX() - w * 0.5f;
    else if (just.testFlags (juce::Justification::right))
        x = area.getRight() - w;

    for (int i = 0; i < text.length(); ++i)
    {
        const auto ch = juce::String::charToString (text[i]);
        g.drawText (ch, juce::Rectangle<float> (x, area.getY(), 24.0f, area.getHeight()),
                    juce::Justification::centredLeft, false);
        x += font.getStringWidthFloat (ch) + tracking;
    }
}

//==============================================================================
SketchLAF::SketchLAF()
{
    setColour (juce::ComboBox::backgroundColourId, sk::panelAlt);
    setColour (juce::ComboBox::textColourId,       sk::text);
    setColour (juce::ComboBox::outlineColourId,    sk::border);
    setColour (juce::ComboBox::arrowColourId,      sk::accent);
    setColour (juce::PopupMenu::backgroundColourId, sk::panelAlt);
    setColour (juce::PopupMenu::textColourId,       sk::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2a2317));
    setColour (juce::PopupMenu::highlightedTextColourId, sk::accent);
    setColour (juce::Label::textColourId, sk::text);
    setColour (juce::TextButton::textColourOffId, sk::dim);
    setColour (juce::TextButton::textColourOnId, sk::accent);
}

juce::Colour SketchLAF::accentOf (const juce::Slider& s)
{
    const juce::var v = s.getProperties().getWithDefault ("accent", (int) sk::accent.getARGB());
    return juce::Colour ((juce::uint32) (int) v);
}

//==============================================================================
void SketchLAF::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                  float pos, float startA, float endA, juce::Slider& slider)
{
    auto area = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const auto centre = area.getCentre();
    const float radius = size * 0.5f - 1.0f;

    const juce::Colour accent = accentOf (slider);
    const bool bipolar = (bool) slider.getProperties().getWithDefault ("bipolar", false);
    const bool hot = slider.isMouseOverOrDragging();

    const float angle = startA + pos * (endA - startA);
    const float arcR  = radius * 0.88f;
    const float bodyR = radius * 0.56f;

    // static tick marks -----------------------------------------------------
    g.setColour (juce::Colour (0xff2b313a));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startA + (float) i / 10.0f * (endA - startA);
        const float r0 = arcR + 3.0f;
        const float r1 = arcR + 5.5f;
        g.drawLine (centre.x + std::sin (a) * r0, centre.y - std::cos (a) * r0,
                    centre.x + std::sin (a) * r1, centre.y - std::cos (a) * r1, 1.0f);
    }

    // track -----------------------------------------------------------------
    {
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startA, endA, true);
        g.setColour (juce::Colour (0xff1c212a));
        g.strokePath (track, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    // value arc -------------------------------------------------------------
    {
        const float fromA = startA + (bipolar ? 0.5f : 0.0f) * (endA - startA);

        juce::Path arc;
        if (angle >= fromA)
            arc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, fromA, angle, true);
        else
            arc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, angle, fromA, false);

        if (! arc.isEmpty())
        {
            g.setColour (accent);
            g.strokePath (arc, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }
    }

    // dial body -------------------------------------------------------------
    g.setColour (juce::Colour (0xff0d1014));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

    g.setColour (hot ? juce::Colour (0xff3c4553) : juce::Colour (0xff262c35));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    // pointer ---------------------------------------------------------------
    {
        const float pIn  = bodyR * 0.22f;
        const float pOut = bodyR * 0.92f;
        juce::Path p;
        p.startNewSubPath (centre.x + std::sin (angle) * pIn, centre.y - std::cos (angle) * pIn);
        p.lineTo          (centre.x + std::sin (angle) * pOut, centre.y - std::cos (angle) * pOut);
        g.setColour (accent);
        g.strokePath (p, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    }

    // bipolar centre notch --------------------------------------------------
    if (bipolar)
    {
        const float a0 = startA + 0.5f * (endA - startA);
        juce::Path mark;
        mark.startNewSubPath (centre.x + std::sin (a0) * (bodyR + 1.0f),
                              centre.y - std::cos (a0) * (bodyR + 1.0f));
        mark.lineTo (centre.x + std::sin (a0) * (bodyR + 4.0f),
                     centre.y - std::cos (a0) * (bodyR + 4.0f));
        g.setColour (juce::Colour (0xff4a5364));
        g.strokePath (mark, juce::PathStrokeType (1.4f));
    }
}

//==============================================================================
void SketchLAF::drawComboBox (juce::Graphics& g, int width, int height, bool,
                              int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);

    g.setColour (sk::panelAlt);
    g.fillRoundedRectangle (r, 3.0f);

    g.setColour (box.isMouseOver() ? sk::borderHi : sk::border);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) width - 15.0f;
    const float ay = (float) height * 0.5f;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.5f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (sk::accent.withAlpha (0.9f));
    g.strokePath (arrow, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
}

void SketchLAF::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (9, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (uiFont (12.5f));
    label.setColour (juce::Label::textColourId, sk::text);
    label.setJustificationType (juce::Justification::centredLeft);
}

//==============================================================================
void SketchLAF::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                      const juce::Colour&, bool highlighted, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();

    juce::Colour fill = on ? juce::Colour (0xff2a2213) : juce::Colour (0xff0e1116);
    juce::Colour edge = on ? sk::accent.withAlpha (0.72f) : sk::border;

    if (down)            fill = fill.brighter (0.10f);
    else if (highlighted) fill = fill.brighter (0.05f);

    if (highlighted && ! on)
        edge = sk::borderHi;

    g.setColour (fill);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (edge);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
}

void SketchLAF::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                bool, bool)
{
    const bool on = button.getToggleState();
    auto area = button.getLocalBounds().toFloat();
    sk::drawTracked (g, button.getButtonText().toUpperCase(),
                     uiFont (10.0f, on),
                     on ? sk::accent : (button.isMouseOver() ? sk::text : sk::dim),
                     area.reduced (2.0f, 0.0f), juce::Justification::centred, 0.9f);
}

void SketchLAF::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (sk::panelAlt);
    g.setColour (sk::border);
    g.drawRect (0, 0, width, height, 1);
}

//==============================================================================
LabelledKnob::LabelledKnob (const juce::String& name, juce::Colour accentColour,
                            bool isBipolar, std::function<juce::String (double)> formatter)
    : label (name), accentColour (accentColour), bipolar (isBipolar),
      valueFormat (std::move (formatter))
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f,
                                juce::MathConstants<float>::pi * 2.78f,
                                true);
    slider.getProperties().set ("accent", (int) accentColour.getARGB());
    slider.getProperties().set ("bipolar", bipolar);
    slider.setMouseDragSensitivity (240);
    slider.setVelocityBasedMode (false);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void LabelledKnob::resized()
{
    auto b = getLocalBounds();
    b.removeFromTop (15);
    b.removeFromBottom (26);
    const int side = juce::jmin (b.getWidth(), b.getHeight());
    slider.setBounds (b.withSizeKeepingCentre (side, side));
}

void LabelledKnob::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    sk::drawTracked (g, label.toUpperCase(), uiFont (9.4f), sk::dim,
                     b.removeFromTop (15.0f), juce::Justification::centred, 1.0f);

    const juce::String valueText = valueFormat
        ? valueFormat (slider.getValue())
        : slider.getTextFromValue (slider.getValue());

    sk::drawTracked (g, valueText, uiFont (10.2f), accentColour.withAlpha (0.95f),
                     b.removeFromBottom (14.0f), juce::Justification::centred, 0.3f);
}
