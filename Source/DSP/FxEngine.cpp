#include "FxEngine.h"

namespace
{
float softClip (float x) noexcept
{
    return std::tanh (x);
}
}

void FxEngine::prepare (double sampleRate, int maxBlockSize, int channels)
{
    currentSampleRate = juce::jmax (1.0, sampleRate);
    numChannels = juce::jmax (1, channels);

    const juce::dsp::ProcessSpec spec {
        currentSampleRate,
        static_cast<juce::uint32> (juce::jmax (1, maxBlockSize)),
        static_cast<juce::uint32> (numChannels)
    };

    lfo1.prepare (currentSampleRate);
    filter.prepare (spec);
    chorus.prepare (spec);
    delayLine.prepare (spec);
    flangerDelay.prepare (spec);
    convolveDelay.prepare (spec);
    hyperDelay.prepare (spec);
    reverb.prepare (spec);
    compressor.prepare (spec);
    reset();
}

void FxEngine::reset()
{
    lfo1.reset();
    smoothedLfo = 0.0f;
    flangerPhase = 0.0f;
    phaserPhase = 0.0f;
    bodePhase = 0.0f;
    filter.reset();
    chorus.reset();
    delayLine.reset();
    flangerDelay.reset();
    convolveDelay.reset();
    hyperDelay.reset();
    reverb.reset();
    compressor.reset();
}

void FxEngine::processBlock (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters)
{
    if (isEnabled (parameters, "distortEnabled"))
        processDistortion (buffer, parameters);

    if (isEnabled (parameters, "filterEnabled"))
        processFilter (buffer, parameters);

    juce::dsp::AudioBlock<float> block { buffer };
    juce::dsp::ProcessContextReplacing<float> context { block };

    if (isEnabled (parameters, "chorusEnabled"))
    {
        chorus.setRate (get (parameters, "chorusRate"));
        chorus.setDepth (get (parameters, "chorusDepth"));
        chorus.setFeedback (get (parameters, "chorusFeedback"));
        chorus.setMix (get (parameters, "chorusMix"));
        chorus.process (context);
    }

    if (isEnabled (parameters, "delayEnabled"))
        processDelay (buffer, parameters);

    if (isEnabled (parameters, "reverbEnabled"))
    {
        const auto macroSpace = get (parameters, "macro3");
        const auto mode = juce::roundToInt (get (parameters, "reverbMode"));
        const auto quality = get (parameters, "quality");
        juce::dsp::Reverb::Parameters reverbParams;
        reverbParams.roomSize = juce::jlimit (0.0f, 1.0f, get (parameters, "reverbSize") + macroSpace * 0.18f + get (parameters, "macro5") * 0.10f + quality * 0.035f);
        reverbParams.damping = juce::jlimit (0.0f, 1.0f, get (parameters, "reverbDamp") - quality * 0.04f);
        reverbParams.width = get (parameters, "reverbWidth");
        reverbParams.wetLevel = juce::jlimit (0.0f, 1.0f, get (parameters, "reverbMix") + macroSpace * 0.10f);

        if (mode == 1)
        {
            reverbParams.roomSize = juce::jlimit (0.0f, 1.0f, reverbParams.roomSize + 0.18f);
            reverbParams.damping = juce::jlimit (0.0f, 1.0f, reverbParams.damping * 0.72f);
            reverbParams.width = juce::jlimit (0.0f, 1.0f, reverbParams.width + 0.12f);
        }
        else if (mode == 2)
        {
            reverbParams.roomSize = juce::jlimit (0.0f, 1.0f, reverbParams.roomSize * 0.72f);
            reverbParams.damping = juce::jlimit (0.0f, 1.0f, reverbParams.damping + 0.24f);
            reverbParams.width = juce::jlimit (0.0f, 1.0f, reverbParams.width * 0.82f);
        }

        reverbParams.dryLevel = 1.0f - reverbParams.wetLevel;
        reverb.setParameters (reverbParams);
        reverb.process (context);
    }

    if (isEnabled (parameters, "compressorEnabled"))
    {
        juce::AudioBuffer<float> dry;
        dry.makeCopyOf (buffer, true);
        const auto knee = get (parameters, "compressorKnee");
        compressor.setThreshold (get (parameters, "compressorThreshold")
                                 + juce::jmap (get (parameters, "macro4"), -8.0f, 6.0f)
                                 + knee * 0.08f);
        compressor.setRatio (get (parameters, "compressorRatio"));
        compressor.setAttack (get (parameters, "compressorAttack"));
        compressor.setRelease (get (parameters, "compressorRelease"));
        juce::dsp::AudioBlock<float> compBlock { buffer };
        juce::dsp::ProcessContextReplacing<float> compContext { compBlock };
        compressor.process (compContext);
        buffer.applyGain (juce::Decibels::decibelsToGain (get (parameters, "compressorMakeup")));
        const auto mix = get (parameters, "compressorMix");
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample (ch, i, dry.getSample (ch, i) + (buffer.getSample (ch, i) - dry.getSample (ch, i)) * mix);
    }

    if (isEnabled (parameters, "eqEnabled"))
        processEQ (buffer, parameters);

    if (isEnabled (parameters, "flangerEnabled"))
        processFlanger (buffer, parameters);

    if (isEnabled (parameters, "phaserEnabled"))
        processPhaser (buffer, parameters);

    if (isEnabled (parameters, "convolveEnabled"))
        processConvolve (buffer, parameters);

    if (isEnabled (parameters, "utilityEnabled"))
        processUtility (buffer, parameters);

    if (isEnabled (parameters, "bodeEnabled"))
        processBode (buffer, parameters);

    if (isEnabled (parameters, "hyperEnabled"))
        processHyper (buffer, parameters);
}

float FxEngine::get (juce::AudioProcessorValueTreeState& parameters, const juce::String& id) const
{
    if (auto* parameter = parameters.getRawParameterValue (id))
        return parameter->load();

    return 0.0f;
}

bool FxEngine::isEnabled (juce::AudioProcessorValueTreeState& parameters, const juce::String& id) const
{
    return get (parameters, id) >= 0.5f;
}

void FxEngine::processDistortion (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters)
{
    const auto macroDrive = (get (parameters, "macro1") - 0.5f) * 10.0f;
    const auto drive = juce::Decibels::decibelsToGain (get (parameters, "distortDrive") + macroDrive + get (parameters, "oversample") * 0.9f);
    const auto bias = get (parameters, "distortBias");
    const auto mix = get (parameters, "distortMix");
    const auto type = juce::roundToInt (get (parameters, "distortType"));
    const auto toneCutoff = get (parameters, "distortTone");
    const auto toneAlpha = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * toneCutoff / static_cast<float> (currentSampleRate));

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer (channel);
        auto toneState = 0.0f;

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto dry = samples[i];
            auto driven = (dry + bias) * drive;
            auto shaped = softClip (driven);

            if (type == 1)
                shaped = juce::jlimit (-1.0f, 1.0f, driven);
            else if (type == 2)
                shaped = driven / (1.0f + std::abs (driven));
            else if (type == 3)
                shaped = std::floor (juce::jlimit (-1.0f, 1.0f, driven) * 16.0f) / 16.0f;

            toneState += toneAlpha * (shaped - toneState);
            const auto wet = toneState;
            samples[i] = dry + (wet - dry) * mix;
        }
    }
}

void FxEngine::processFilter (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters)
{
    juce::AudioBuffer<float> dry;
    dry.makeCopyOf (buffer, true);
    const auto lfoRate = get (parameters, "lfo1Rate");
    const auto lfoAmount = get (parameters, "lfo1Amount");
    const auto lfoPhase = get (parameters, "lfo1Phase");
    const auto smooth = get (parameters, "lfo1Smooth");
    const auto wave = static_cast<LfoSource::Waveform> (juce::roundToInt (get (parameters, "lfo1Wave")));
    const auto rawLfoValue = lfo1.getNextValue (lfoRate, lfoPhase, wave);
    smoothedLfo += (rawLfoValue - smoothedLfo) * juce::jmap (smooth, 0.55f, 0.02f);
    const auto lfoValue = smoothedLfo;

    auto cutoff = get (parameters, "filterCutoff");
    cutoff *= juce::jmap (get (parameters, "filterKeytrack"), 0.82f, 1.18f);
    cutoff *= juce::jmap (get (parameters, "macro2"), 0.72f, 1.36f);
    cutoff *= juce::jmap (get (parameters, "macro8"), 0.86f, 1.22f);
    cutoff *= 1.0f + (lfoValue * lfoAmount * 0.65f);
    cutoff = juce::jlimit (20.0f, static_cast<float> (currentSampleRate * 0.45), cutoff);

    filter.setCutoffFrequency (cutoff);
    filter.setResonance (get (parameters, "filterRes"));

    switch (juce::roundToInt (get (parameters, "filterType")))
    {
        case 2:  filter.setType (juce::dsp::StateVariableTPTFilterType::highpass); break;
        case 3:  filter.setType (juce::dsp::StateVariableTPTFilterType::bandpass); break;
        default: filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass); break;
    }

    const auto drive = juce::Decibels::decibelsToGain (get (parameters, "filterDrive"));

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer (channel);

        for (int i = 0; i < buffer.getNumSamples(); ++i)
            samples[i] = softClip (samples[i] * drive);
    }

    juce::dsp::AudioBlock<float> block { buffer };
    juce::dsp::ProcessContextReplacing<float> context { block };
    filter.process (context);

    const auto mix = get (parameters, "filterMix");
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            buffer.setSample (channel, i, dry.getSample (channel, i) + (buffer.getSample (channel, i) - dry.getSample (channel, i)) * mix);
}

void FxEngine::processEQ (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters)
{
    const auto lowGain = juce::Decibels::decibelsToGain (get (parameters, "eqLowGain"));
    const auto highGain = juce::Decibels::decibelsToGain (get (parameters, "eqHighGain"));
    const auto lowAlpha = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * get (parameters, "eqLowFreq") / static_cast<float> (currentSampleRate));
    const auto highAlpha = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * get (parameters, "eqHighFreq") / static_cast<float> (currentSampleRate));

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer (channel);
        auto low = 0.0f;
        auto highLow = 0.0f;

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto x = samples[i];
            low += lowAlpha * (x - low);
            highLow += highAlpha * (x - highLow);
            const auto high = x - highLow;
            samples[i] = x + low * (lowGain - 1.0f) + high * (highGain - 1.0f);
        }
    }
}

void FxEngine::processFlanger (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters)
{
    const auto rate = get (parameters, "flangerRate");
    const auto depth = get (parameters, "flangerDepth");
    const auto feedback = get (parameters, "flangerFeedback");
    const auto phase = get (parameters, "flangerPhase") * juce::MathConstants<float>::twoPi;
    const auto mix = get (parameters, "flangerMix");

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const auto baseLfo = std::sin (flangerPhase);
        flangerPhase += juce::MathConstants<float>::twoPi * rate / static_cast<float> (currentSampleRate);
        if (flangerPhase > juce::MathConstants<float>::twoPi)
            flangerPhase -= juce::MathConstants<float>::twoPi;

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const auto channelLfo = channel == 0 ? baseLfo : std::sin (flangerPhase + phase);
            const auto delaySamples = 1.0f + (2.0f + 12.0f * (0.5f + 0.5f * channelLfo) * depth) * static_cast<float> (currentSampleRate) * 0.001f;
            const auto input = buffer.getSample (channel, i);
            const auto delayed = flangerDelay.popSample (channel, delaySamples);
            flangerDelay.pushSample (channel, input + delayed * feedback);
            buffer.setSample (channel, i, input + (delayed - input) * mix);
        }
    }
}

void FxEngine::processPhaser (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters)
{
    const auto rate = get (parameters, "phaserRate");
    const auto depth = get (parameters, "phaserDepth");
    const auto center = get (parameters, "phaserCenter");
    const auto feedback = get (parameters, "phaserFeedback");
    const auto mix = get (parameters, "phaserMix");

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto state = 0.0f;
        auto fb = 0.0f;
        auto* samples = buffer.getWritePointer (channel);

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto lfo = 0.5f + 0.5f * std::sin (phaserPhase + (channel == 0 ? 0.0f : juce::MathConstants<float>::halfPi));
            const auto freq = juce::jlimit (40.0f, static_cast<float> (currentSampleRate * 0.4), center * (0.35f + depth * 2.2f * lfo));
            const auto alpha = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * freq / static_cast<float> (currentSampleRate));
            const auto dry = samples[i];
            state += alpha * ((dry + fb * feedback) - state);
            const auto wet = dry - 2.0f * state;
            fb = wet;
            samples[i] = dry + (wet - dry) * mix;
            phaserPhase += juce::MathConstants<float>::twoPi * rate / static_cast<float> (currentSampleRate * buffer.getNumChannels());
            if (phaserPhase > juce::MathConstants<float>::twoPi)
                phaserPhase -= juce::MathConstants<float>::twoPi;
        }
    }
}

void FxEngine::processDelay (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters)
{
    const auto delaySamples = static_cast<float> (currentSampleRate * get (parameters, "delayTime") * 0.001);
    const auto macroSpace = get (parameters, "macro3");
    const auto feedback = juce::jlimit (0.0f, 0.96f, get (parameters, "delayFeedback") + macroSpace * 0.12f);
    const auto mix = juce::jlimit (0.0f, 1.0f, get (parameters, "delayMix") + macroSpace * 0.10f);
    const auto toneCutoff = get (parameters, "delayTone") * juce::jmap (get (parameters, "macro7"), 0.65f, 1.35f);
    const auto toneAlpha = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * toneCutoff / static_cast<float> (currentSampleRate));
    std::array<float, 2> toneState {};

    delayLine.setDelay (juce::jlimit (1.0f, 191999.0f, delaySamples));

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const auto input = buffer.getSample (channel, sample);
            const auto delayed = delayLine.popSample (channel, delaySamples);
            auto& state = toneState[static_cast<size_t> (juce::jmin (channel, 1))];
            state += toneAlpha * (delayed - state);
            delayLine.pushSample (channel, input + state * feedback);
            buffer.setSample (channel, sample, input + (state - input) * mix);
        }
    }
}

void FxEngine::processConvolve (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters)
{
    const auto length = get (parameters, "convolveLength");
    const auto mix = get (parameters, "convolveMix");
    const auto ir = juce::roundToInt (get (parameters, "convolveIr"));
    const auto toneCutoff = get (parameters, "convolveTone") * (ir == 1 ? 0.72f : ir == 2 ? 1.42f : ir == 3 ? 0.58f : 1.0f);
    const auto toneAlpha = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * toneCutoff / static_cast<float> (currentSampleRate));
    const auto irScale = ir == 1 ? 1.55f : ir == 2 ? 0.48f : ir == 3 ? 2.2f : 1.0f;
    const auto delaySamples = (320.0f + length * 4200.0f) * irScale;
    std::array<float, 2> tone {};

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const auto dry = buffer.getSample (channel, i);
            const auto tap1 = convolveDelay.popSample (channel, delaySamples);
            const auto tap2 = convolveDelay.popSample (channel, delaySamples * 0.61f);
            const auto tap3 = convolveDelay.popSample (channel, delaySamples * 0.29f);
            auto wet = tap1 * 0.50f + tap2 * (ir == 2 ? -0.42f : 0.32f) + tap3 * (ir == 3 ? 0.42f : 0.18f);
            if (ir == 3)
                wet = tap1 * 0.18f + tap2 * 0.32f + tap3 * 0.50f;
            auto& state = tone[static_cast<size_t> (juce::jmin (channel, 1))];
            state += toneAlpha * (wet - state);
            wet = state;
            convolveDelay.pushSample (channel, dry + wet * (ir == 2 ? 0.12f : 0.22f));
            buffer.setSample (channel, i, dry + (wet - dry) * mix);
        }
    }

    if (buffer.getNumChannels() >= 2)
    {
        const auto width = get (parameters, "convolveWidth") * juce::jmap (get (parameters, "macro6"), 0.75f, 1.35f);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto l = buffer.getSample (0, i);
            const auto r = buffer.getSample (1, i);
            const auto mid = 0.5f * (l + r);
            const auto side = 0.5f * (l - r) * width;
            buffer.setSample (0, i, mid + side);
            buffer.setSample (1, i, mid - side);
        }
    }
}

void FxEngine::processUtility (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters)
{
    juce::AudioBuffer<float> dry;
    dry.makeCopyOf (buffer, true);
    const auto gain = juce::Decibels::decibelsToGain (get (parameters, "utilityGain"));
    const auto pan = get (parameters, "utilityPan");
    const auto balance = get (parameters, "utilityBalance");
    const auto mix = get (parameters, "utilityMix");

    if (buffer.getNumChannels() >= 2)
    {
        auto leftGain = gain * juce::jlimit (0.0f, 1.5f, 1.0f - pan * 0.5f - balance * 0.5f);
        auto rightGain = gain * juce::jlimit (0.0f, 1.5f, 1.0f + pan * 0.5f + balance * 0.5f);

        buffer.applyGain (0, 0, buffer.getNumSamples(), leftGain);
        buffer.applyGain (1, 0, buffer.getNumSamples(), rightGain);
    }
    else
        buffer.applyGain (gain);

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            buffer.setSample (ch, i, dry.getSample (ch, i) + (buffer.getSample (ch, i) - dry.getSample (ch, i)) * mix);
}

void FxEngine::processBode (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters)
{
    const auto shift = get (parameters, "bodeShift") + get (parameters, "bodeFine");
    const auto mode = juce::roundToInt (get (parameters, "bodeMode"));
    const auto feedback = get (parameters, "bodeFeedback");
    const auto mix = get (parameters, "bodeMix");
    float fb = 0.0f;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        bodePhase += juce::MathConstants<float>::twoPi * shift / static_cast<float> (currentSampleRate);
        if (bodePhase > juce::MathConstants<float>::twoPi)
            bodePhase -= juce::MathConstants<float>::twoPi;

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const auto dry = buffer.getSample (channel, i);
            const auto osc = mode == 1 ? std::sin (-bodePhase)
                           : mode == 2 && channel == 1 ? std::cos (bodePhase)
                           : mode == 3 ? std::sin (bodePhase) * std::cos (bodePhase)
                           : std::sin (bodePhase);
            const auto wet = (dry + fb * feedback) * osc;
            fb = wet;
            buffer.setSample (channel, i, dry + (wet - dry) * mix);
        }
    }
}

void FxEngine::processHyper (juce::AudioBuffer<float>& buffer, juce::AudioProcessorValueTreeState& parameters)
{
    const auto mix = get (parameters, "hyperMix");
    const auto detune = get (parameters, "hyperDetune");
    const auto width = get (parameters, "hyperWidth");
    const auto voices = juce::jlimit (1, 8, juce::roundToInt (get (parameters, "hyperVoices")));
    juce::AudioBuffer<float> dry;
    dry.makeCopyOf (buffer, true);

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const auto input = buffer.getSample (channel, i);
            auto wet = 0.0f;

            for (int voice = 0; voice < voices; ++voice)
            {
                const auto delay = 80.0f + (voice + 1) * (34.0f + detune * 260.0f);
                wet += hyperDelay.popSample (channel, delay) / static_cast<float> (voices);
            }

            hyperDelay.pushSample (channel, input);
            buffer.setSample (channel, i, input + (wet - input) * mix);
        }
    }

    if (buffer.getNumChannels() >= 2)
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto l = buffer.getSample (0, i);
            const auto r = buffer.getSample (1, i);
            const auto mid = 0.5f * (l + r);
            const auto side = 0.5f * (l - r) * width;
            buffer.setSample (0, i, dry.getSample (0, i) + ((mid + side) - dry.getSample (0, i)) * mix);
            buffer.setSample (1, i, dry.getSample (1, i) + ((mid - side) - dry.getSample (1, i)) * mix);
        }
    }
}
