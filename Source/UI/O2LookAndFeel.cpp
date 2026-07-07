#include "O2LookAndFeel.h"

O2LookAndFeel::O2LookAndFeel()
{
    setColour (juce::Label::textColourId, ink());
    setColour (juce::TextButton::textColourOffId, ink());
    setColour (juce::TextButton::textColourOnId, ink());
    setColour (juce::ComboBox::textColourId, ink());
    setColour (juce::ComboBox::outlineColourId, line());
    setColour (juce::PopupMenu::backgroundColourId, juce::Colours::white);
    setColour (juce::PopupMenu::textColourId, ink());
}

void O2LookAndFeel::drawRotarySlider (juce::Graphics& g,
                                      int x,
                                      int y,
                                      int width,
                                      int height,
                                      float sliderPosProportional,
                                      float rotaryStartAngle,
                                      float rotaryEndAngle,
                                      juce::Slider&)
{
    const auto bounds = juce::Rectangle<float> (static_cast<float> (x),
                                               static_cast<float> (y),
                                               static_cast<float> (width),
                                               static_cast<float> (height)).reduced (5.0f);
    const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const auto angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    g.setColour (juce::Colours::white);
    g.fillEllipse (bounds.withSizeKeepingCentre (radius * 2.0f, radius * 2.0f));

    g.setColour (line());
    g.drawEllipse (bounds.withSizeKeepingCentre (radius * 2.0f, radius * 2.0f), 1.2f);

    juce::Path backgroundArc;
    backgroundArc.addCentredArc (centre.x, centre.y, radius - 3.0f, radius - 3.0f,
                                 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (juce::Colour (0xffececec));
    g.strokePath (backgroundArc, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path activeArc;
    activeArc.addCentredArc (centre.x, centre.y, radius - 3.0f, radius - 3.0f,
                             0.0f, rotaryStartAngle, angle, true);
    g.setColour (ink());
    g.strokePath (activeArc, juce::PathStrokeType (4.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path pointer;
    pointer.addRectangle (-1.0f, -radius + 7.0f, 2.0f, radius * 0.35f);
    g.setColour (ink());
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void O2LookAndFeel::drawButtonBackground (juce::Graphics& g,
                                          juce::Button& button,
                                          const juce::Colour&,
                                          bool shouldDrawButtonAsHighlighted,
                                          bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    auto fill = juce::Colours::white;

    if (button.getToggleState())
        fill = juce::Colour (0xfff0f0ef);
    if (shouldDrawButtonAsHighlighted)
        fill = fill.darker (0.025f);
    if (shouldDrawButtonAsDown)
        fill = fill.darker (0.06f);

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (line());
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
}

void O2LookAndFeel::drawComboBox (juce::Graphics& g,
                                  int width,
                                  int height,
                                  bool,
                                  int,
                                  int,
                                  int,
                                  int,
                                  juce::ComboBox&)
{
    auto bounds = juce::Rectangle<float> (0.5f, 0.5f, static_cast<float> (width) - 1.0f, static_cast<float> (height) - 1.0f);
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (line());
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    juce::Path arrow;
    const auto cx = static_cast<float> (width - 19);
    const auto cy = static_cast<float> (height / 2);
    arrow.startNewSubPath (cx - 4.0f, cy - 2.0f);
    arrow.lineTo (cx, cy + 2.5f);
    arrow.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (ink());
    g.strokePath (arrow, juce::PathStrokeType (1.7f));
}

void O2LookAndFeel::drawToggleButton (juce::Graphics& g,
                                      juce::ToggleButton& button,
                                      bool shouldDrawButtonAsHighlighted,
                                      bool)
{
    const auto area = button.getLocalBounds().removeFromLeft (24).reduced (4).toFloat();
    g.setColour (shouldDrawButtonAsHighlighted ? juce::Colour (0xffededeb) : juce::Colours::white);
    g.fillEllipse (area);
    g.setColour (ink());
    g.drawEllipse (area, 1.4f);

    if (button.getToggleState())
    {
        g.drawLine (area.getCentreX(), area.getY() + 3.0f, area.getCentreX(), area.getCentreY(), 1.6f);

        juce::Path arc;
        const auto arcArea = area.reduced (3.0f);
        arc.addCentredArc (arcArea.getCentreX(),
                           arcArea.getCentreY(),
                           arcArea.getWidth() * 0.5f,
                           arcArea.getHeight() * 0.5f,
                           0.0f,
                           juce::MathConstants<float>::pi * 0.23f,
                           juce::MathConstants<float>::pi * 1.54f,
                           true);
        g.strokePath (arc, juce::PathStrokeType (1.6f));
    }
}

juce::Font O2LookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return juce::FontOptions (juce::jmin (15.0f, static_cast<float> (buttonHeight) * 0.42f), juce::Font::bold);
}

juce::Font O2LookAndFeel::getLabelFont (juce::Label&)
{
    return juce::FontOptions (13.0f, juce::Font::bold);
}
