#pragma once

#include <JuceHeader.h>

class LfoSource
{
public:
    enum class Waveform
    {
        sine = 0,
        triangle,
        square,
        saw,
        random
    };

    void prepare (double newSampleRate) noexcept;
    void reset() noexcept;
    float getNextValue (float rateHz, float phaseOffset, Waveform waveform) noexcept;

private:
    double sampleRate = 44100.0;
    double phase = 0.0;
    float heldRandom = 0.0f;
};
