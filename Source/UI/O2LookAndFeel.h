#pragma once

#include <JuceHeader.h>

class O2LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    O2LookAndFeel();

    void drawRotarySlider (juce::Graphics&,
                           int x,
                           int y,
                           int width,
                           int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&,
                               juce::Button&,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;

    void drawComboBox (juce::Graphics&,
                       int width,
                       int height,
                       bool isButtonDown,
                       int buttonX,
                       int buttonY,
                       int buttonW,
                       int buttonH,
                       juce::ComboBox&) override;

    void drawToggleButton (juce::Graphics&,
                           juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getLabelFont (juce::Label&) override;

    static juce::Colour ink() noexcept { return juce::Colour (0xff050505); }
    static juce::Colour line() noexcept { return juce::Colour (0xffd6d6d6); }
    static juce::Colour panel() noexcept { return juce::Colour (0xfffbfbfb); }
    static juce::Colour paper() noexcept { return juce::Colour (0xfff7f7f5); }
};
