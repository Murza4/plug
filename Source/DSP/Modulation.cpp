#include "Modulation.h"

void LfoSource::prepare (double newSampleRate) noexcept
{
    sampleRate = juce::jmax (1.0, newSampleRate);
    reset();
}

void LfoSource::reset() noexcept
{
    phase = 0.0;
    heldRandom = 0.0f;
}

float LfoSource::getNextValue (float rateHz, float phaseOffset, Waveform waveform) noexcept
{
    const auto wrapped = std::fmod (phase + phaseOffset + 1.0, 1.0);
    float value = 0.0f;

    switch (waveform)
    {
        case Waveform::sine:
            value = std::sin (juce::MathConstants<float>::twoPi * static_cast<float> (wrapped));
            break;

        case Waveform::triangle:
            value = 4.0f * std::abs (static_cast<float> (wrapped) - 0.5f) - 1.0f;
            break;

        case Waveform::square:
            value = wrapped < 0.5 ? 1.0f : -1.0f;
            break;

        case Waveform::saw:
            value = static_cast<float> (wrapped * 2.0 - 1.0);
            break;

        case Waveform::random:
            value = heldRandom;
            break;
    }

    const auto increment = juce::jlimit (0.0, 0.5, static_cast<double> (rateHz) / sampleRate);
    const auto previousPhase = phase;
    phase += increment;

    if (phase >= 1.0)
    {
        phase -= std::floor (phase);

        if (waveform == Waveform::random || previousPhase > phase)
            heldRandom = juce::Random::getSystemRandom().nextFloat() * 2.0f - 1.0f;
    }

    return value;
}
