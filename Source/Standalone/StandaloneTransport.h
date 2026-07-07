#pragma once

#include <JuceHeader.h>

class StandaloneTransport
{
public:
    StandaloneTransport();

    void prepare (double playbackSampleRate);

    bool loadFile (const juce::File& file);
    void play();
    void stop();

    bool hasFile() const noexcept;
    bool shouldRenderFile() const noexcept;
    void renderNextBlock (juce::AudioBuffer<float>& destination);

    juce::AudioBuffer<float> getSourceBufferCopy() const;
    bool writeBufferToFile (const juce::File& destination,
                            const juce::AudioBuffer<float>& buffer,
                            double sampleRate) const;

    double getSourceSampleRate() const noexcept;
    juce::String getLoadedFileName() const;

private:
    mutable juce::CriticalSection lock;
    juce::AudioFormatManager formatManager;
    juce::AudioBuffer<float> sourceBuffer;
    juce::String loadedFileName;
    double sourceSampleRate = 44100.0;
    double outputSampleRate = 44100.0;
    int readPosition = 0;
    std::atomic_bool fileLoaded { false };
    std::atomic_bool playing { false };
};
