#pragma once

#include <JuceHeader.h>
#include "O2LookAndFeel.h"

struct ModuleInfo
{
    juce::String name;
    juce::String enabledId;
    std::array<juce::String, 4> paramIds;
    std::array<juce::String, 4> labels;
};

const std::array<ModuleInfo, 12>& getModuleInfos();

class LabeledKnob final : public juce::Component
{
public:
    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    LabeledKnob();

    void attach (juce::AudioProcessorValueTreeState& state,
                 const juce::String& parameterId,
                 const juce::String& text);

    juce::Slider& getSlider() noexcept { return slider; }
    void resized() override;

private:
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<Attachment> attachment;
};

class LabeledCombo final : public juce::Component
{
public:
    using Attachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    LabeledCombo();

    void attach (juce::AudioProcessorValueTreeState& state,
                 const juce::String& parameterId,
                 const juce::String& text);

    juce::ComboBox& getComboBox() noexcept { return combo; }
    void resized() override;

private:
    juce::Label label;
    juce::ComboBox combo;
    std::unique_ptr<Attachment> attachment;
};

class FilterCurveComponent final : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
};

class LfoShapeComponent final : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
};

class RackPowerButton final : public juce::ToggleButton
{
public:
    void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

class RackEditButton final : public juce::Button
{
public:
    RackEditButton();
    void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

class RackRow final : public juce::Component
{
public:
    using ToggleAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    RackRow (juce::AudioProcessorValueTreeState& state, int indexToUse);

    std::function<void(int)> onSelected;
    void setSelected (bool shouldBeSelected);
    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    int index = 0;
    bool selected = false;
    RackPowerButton power;
    RackEditButton edit;
    std::unique_ptr<ToggleAttachment> powerAttachment;
};

class RackPanel final : public juce::Component
{
public:
    explicit RackPanel (juce::AudioProcessorValueTreeState& state);

    std::function<void(int)> onModuleSelected;
    std::function<void()> onAddEffect;
    std::function<void()> onRackMenu;
    void setSelectedIndex (int newIndex);
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    juce::TextButton addButton { "+" };
    juce::TextButton menuButton { "=" };
    juce::TextButton dropButton { "+\nDRAG FX HERE" };
    std::array<std::unique_ptr<RackRow>, 12> rows;
    int selectedIndex = 1;
};
