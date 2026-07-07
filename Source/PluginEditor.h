#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/O2LookAndFeel.h"
#include "UI/PluginPanels.h"

class O2FxAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit O2FxAudioProcessorEditor (O2FxAudioProcessor&);
    ~O2FxAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void setSelectedModule (int index);
    void applyPreset (int presetId);
    void setParameterValue (const juce::String& parameterId, float plainValue);
    void configureStandaloneButtons();
    void openAudioFile();
    void exportAudioFile();
    void savePresetToFile();
    void showMainMenu();
    void showRackMenu();
    void addOrEnableNextEffect();
    void applyModulationView (int modulationId);
    void timerCallback() override;

    void drawLogo (juce::Graphics& g, juce::Rectangle<int> area);
    void drawSection (juce::Graphics& g, juce::Rectangle<int> area);

    O2FxAudioProcessor& audioProcessor;
    O2LookAndFeel lookAndFeel;

    RackPanel rack;
    FilterCurveComponent filterCurve;
    LfoShapeComponent lfoShape;

    LabeledKnob topMix;
    LabeledKnob modulationAmount;
    LabeledKnob modulationRate;
    LabeledKnob modulationPhase;
    LabeledKnob modulationSmooth;
    LabeledCombo lfoWave;

    std::array<std::unique_ptr<LabeledKnob>, 4> moduleKnobs;
    std::array<std::unique_ptr<LabeledKnob>, 8> macroKnobs;
    std::array<std::unique_ptr<LabeledKnob>, 4> globalKnobs;

    LabeledCombo filterType;
    LabeledCombo moduleMode;
    LabeledCombo oversample;
    LabeledCombo quality;

    juce::ComboBox presetSelector;
    juce::ComboBox modSelector;
    juce::TextButton previousPreset { "<" };
    juce::TextButton nextPreset { ">" };
    juce::TextButton savePreset { "S" };
    juce::TextButton menuButton { "=" };
    juce::TextButton openButton { "OPEN" };
    juce::TextButton playButton { "PLAY" };
    juce::TextButton stopButton { "STOP" };
    juce::TextButton exportButton { "EXPORT" };
    juce::Label fileLabel;
    std::array<juce::TextButton, 6> modTabs {
        juce::TextButton { "LFO 1" },
        juce::TextButton { "LFO 2" },
        juce::TextButton { "ENV 1" },
        juce::TextButton { "ENV 2" },
        juce::TextButton { "SEQ 1" },
        juce::TextButton { "SEQ 2" }
    };

    std::unique_ptr<juce::FileChooser> fileChooser;

    int selectedModule = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (O2FxAudioProcessorEditor)
};
