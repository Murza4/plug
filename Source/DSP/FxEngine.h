#pragma once

#include <JuceHeader.h>
#include "Modulation.h"

class FxEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize, int channels);
    void reset();
    void processBlock (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters);

private:
    float get (juce::AudioProcessorValueTreeState& parameters, const juce::String& id) const;
    bool isEnabled (juce::AudioProcessorValueTreeState& parameters, const juce::String& id) const;

    void processDistortion (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters);
    void processFilter (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters);
    void processEQ (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters);
    void processFlanger (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters);
    void processPhaser (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters);
    void processDelay (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters);
    void processConvolve (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters);
    void processUtility (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters);
    void processBode (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters);
    void processHyper (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters);

    double currentSampleRate = 44100.0;
    int numChannels = 2;
    float smoothedLfo = 0.0f;
    float flangerPhase = 0.0f;
    float phaserPhase = 0.0f;
    float bodePhase = 0.0f;

    LfoSource lfo1;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::dsp::Chorus<float> chorus;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine { 192000 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> flangerDelay { 4096 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> convolveDelay { 96000 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> hyperDelay { 8192 };
    juce::dsp::Reverb reverb;
    juce::dsp::Compressor<float> compressor;
};
