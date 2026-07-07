#pragma once

#include <JuceHeader.h>
#include "DSP/FxEngine.h"
#include "Standalone/StandaloneTransport.h"

class O2FxAudioProcessor final : public juce::AudioProcessor
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    O2FxAudioProcessor();
    ~O2FxAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "O2 FX"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    APVTS parameters;
    FxEngine& getFxEngine() noexcept { return fxEngine; }

    bool loadStandaloneFile (const juce::File& file);
    void playStandaloneFile();
    void stopStandaloneFile();
    bool exportStandaloneFile (const juce::File& destination);
    bool hasStandaloneFile() const noexcept;
    juce::String getLoadedFileName() const;

    static APVTS::ParameterLayout createParameterLayout();

private:
    float getParameter (const juce::String& id) const;
    void applyGlobalControls (juce::AudioBuffer<float>& buffer, float dryWet);
    void processOfflineBuffer (juce::AudioBuffer<float>& buffer, double sourceSampleRate);

    FxEngine fxEngine;
    StandaloneTransport standaloneTransport;

    juce::AudioBuffer<float> dryBuffer;
    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (O2FxAudioProcessor)
};
