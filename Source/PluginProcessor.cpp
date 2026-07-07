#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr float minusInfinityDb = -72.0f;

std::unique_ptr<juce::RangedAudioParameter> floatParam (
    const juce::String& id,
    const juce::String& name,
    float min,
    float max,
    float def,
    float centre = 0.0f,
    const juce::String& suffix = {})
{
    juce::NormalisableRange<float> range { min, max };

    if (centre > min && centre < max)
        range.setSkewForCentre (centre);

    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, 1 },
        name,
        range,
        def,
        suffix);
}

std::unique_ptr<juce::RangedAudioParameter> boolParam (
    const juce::String& id,
    const juce::String& name,
    bool def)
{
    return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def);
}

std::unique_ptr<juce::RangedAudioParameter> choiceParam (
    const juce::String& id,
    const juce::String& name,
    juce::StringArray choices,
    int def)
{
    return std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { id, 1 },
        name,
        std::move (choices),
        def);
}
}

O2FxAudioProcessor::O2FxAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "O2FX_STATE", createParameterLayout())
{
}

void O2FxAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlock;
    fxEngine.prepare (sampleRate, samplesPerBlock, juce::jmax (1, getTotalNumOutputChannels()));
    standaloneTransport.prepare (sampleRate);
    dryBuffer.setSize (juce::jmax (1, getTotalNumOutputChannels()), samplesPerBlock);
}

void O2FxAudioProcessor::releaseResources()
{
    fxEngine.reset();
}

bool O2FxAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainOut = layouts.getMainOutputChannelSet();
    const auto& mainIn = layouts.getMainInputChannelSet();
    return mainOut == juce::AudioChannelSet::mono()
        || (mainOut == juce::AudioChannelSet::stereo() && mainIn == mainOut);
}

void O2FxAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int channel = getTotalNumInputChannels(); channel < getTotalNumOutputChannels(); ++channel)
        buffer.clear (channel, 0, buffer.getNumSamples());

    if (standaloneTransport.shouldRenderFile())
        standaloneTransport.renderNextBlock (buffer);

    dryBuffer.makeCopyOf (buffer, true);

    const auto inputGain = juce::Decibels::decibelsToGain (getParameter ("inputGain"), minusInfinityDb);
    buffer.applyGain (inputGain);

    fxEngine.processBlock (buffer, parameters);
    applyGlobalControls (buffer, getParameter ("dryWet"));

    const auto outputGain = juce::Decibels::decibelsToGain (getParameter ("outputGain"), minusInfinityDb);
    buffer.applyGain (outputGain);
}

void O2FxAudioProcessor::applyGlobalControls (juce::AudioBuffer<float>& buffer, float dryWet)
{
    dryWet = juce::jlimit (0.0f, 1.0f, dryWet);

    if (dryBuffer.getNumSamples() == buffer.getNumSamples())
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* wet = buffer.getWritePointer (channel);
            const auto* dry = dryBuffer.getReadPointer (juce::jmin (channel, dryBuffer.getNumChannels() - 1));

            for (int i = 0; i < buffer.getNumSamples(); ++i)
                wet[i] = dry[i] + (wet[i] - dry[i]) * dryWet;
        }
    }

    if (buffer.getNumChannels() >= 2)
    {
        const auto width = getParameter ("width");
        auto* left = buffer.getWritePointer (0);
        auto* right = buffer.getWritePointer (1);

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto mid = 0.5f * (left[i] + right[i]);
            const auto side = 0.5f * (left[i] - right[i]) * width;
            left[i] = mid + side;
            right[i] = mid - side;
        }
    }
}

juce::AudioProcessorEditor* O2FxAudioProcessor::createEditor()
{
    return new O2FxAudioProcessorEditor (*this);
}

void O2FxAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void O2FxAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

float O2FxAudioProcessor::getParameter (const juce::String& id) const
{
    if (auto* value = parameters.getRawParameterValue (id))
        return value->load();

    return 0.0f;
}

bool O2FxAudioProcessor::loadStandaloneFile (const juce::File& file)
{
    return standaloneTransport.loadFile (file);
}

void O2FxAudioProcessor::playStandaloneFile()
{
    standaloneTransport.play();
}

void O2FxAudioProcessor::stopStandaloneFile()
{
    standaloneTransport.stop();
}

bool O2FxAudioProcessor::exportStandaloneFile (const juce::File& destination)
{
    if (! standaloneTransport.hasFile())
        return false;

    auto rendered = standaloneTransport.getSourceBufferCopy();
    processOfflineBuffer (rendered, standaloneTransport.getSourceSampleRate());
    return standaloneTransport.writeBufferToFile (destination, rendered, standaloneTransport.getSourceSampleRate());
}

bool O2FxAudioProcessor::hasStandaloneFile() const noexcept
{
    return standaloneTransport.hasFile();
}

juce::String O2FxAudioProcessor::getLoadedFileName() const
{
    return standaloneTransport.getLoadedFileName();
}

void O2FxAudioProcessor::processOfflineBuffer (juce::AudioBuffer<float>& buffer, double sourceSampleRate)
{
    FxEngine offlineEngine;
    offlineEngine.prepare (sourceSampleRate, currentBlockSize, buffer.getNumChannels());

    juce::AudioBuffer<float> chunk (buffer.getNumChannels(), currentBlockSize);
    juce::AudioBuffer<float> dryChunk (buffer.getNumChannels(), currentBlockSize);

    for (int offset = 0; offset < buffer.getNumSamples(); offset += currentBlockSize)
    {
        const auto count = juce::jmin (currentBlockSize, buffer.getNumSamples() - offset);
        chunk.clear();

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            chunk.copyFrom (channel, 0, buffer, channel, offset, count);

        dryChunk.makeCopyOf (chunk, true);
        chunk.applyGain (juce::Decibels::decibelsToGain (getParameter ("inputGain"), minusInfinityDb));
        offlineEngine.processBlock (chunk, parameters);

        const auto dryWet = getParameter ("dryWet");
        for (int channel = 0; channel < chunk.getNumChannels(); ++channel)
        {
            auto* wet = chunk.getWritePointer (channel);
            const auto* dry = dryChunk.getReadPointer (channel);

            for (int i = 0; i < count; ++i)
                wet[i] = dry[i] + (wet[i] - dry[i]) * dryWet;
        }

        chunk.applyGain (juce::Decibels::decibelsToGain (getParameter ("outputGain"), minusInfinityDb));

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.copyFrom (channel, offset, chunk, channel, 0, count);
    }
}

O2FxAudioProcessor::APVTS::ParameterLayout O2FxAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (floatParam ("dryWet", "Dry / Wet", 0.0f, 1.0f, 0.82f));
    params.push_back (floatParam ("width", "Width", 0.0f, 2.0f, 1.0f));
    params.push_back (floatParam ("inputGain", "Input Gain", -24.0f, 24.0f, 0.0f, 0.0f, " dB"));
    params.push_back (floatParam ("outputGain", "Output Gain", -24.0f, 24.0f, 0.0f, 0.0f, " dB"));
    params.push_back (choiceParam ("oversample", "Oversample", { "1x", "2x", "4x", "8x" }, 1));
    params.push_back (choiceParam ("quality", "Quality", { "Draft", "High", "Ultra" }, 1));

    params.push_back (floatParam ("lfo1Rate", "LFO 1 Rate", 0.05f, 20.0f, 1.0f, 1.0f, " Hz"));
    params.push_back (floatParam ("lfo1Amount", "LFO 1 Amount", 0.0f, 1.0f, 0.25f));
    params.push_back (floatParam ("lfo1Phase", "LFO 1 Phase", 0.0f, 1.0f, 0.0f));
    params.push_back (floatParam ("lfo1Smooth", "LFO 1 Smooth", 0.0f, 1.0f, 0.35f));
    params.push_back (choiceParam ("lfo1Wave", "LFO 1 Wave", { "Sine", "Triangle", "Square", "Saw", "Random" }, 0));

    for (int i = 1; i <= 8; ++i)
        params.push_back (floatParam ("macro" + juce::String (i), "Macro " + juce::String (i), 0.0f, 1.0f, 0.5f));

    params.push_back (boolParam ("distortEnabled", "Distort Enabled", true));
    params.push_back (choiceParam ("distortType", "Distort Type", { "Soft", "Hard", "Overdrive", "Bitcrush" }, 0));
    params.push_back (floatParam ("distortDrive", "Distort Drive", 0.0f, 24.0f, 9.0f, 0.0f, " dB"));
    params.push_back (floatParam ("distortTone", "Distort Tone", 1000.0f, 18000.0f, 7500.0f, 3500.0f, " Hz"));
    params.push_back (floatParam ("distortBias", "Distort Bias", -0.5f, 0.5f, 0.0f));
    params.push_back (floatParam ("distortMix", "Distort Mix", 0.0f, 1.0f, 0.62f));

    params.push_back (boolParam ("eqEnabled", "EQ Enabled", true));
    params.push_back (floatParam ("eqLowFreq", "EQ Low Freq", 40.0f, 1200.0f, 180.0f, 220.0f, " Hz"));
    params.push_back (floatParam ("eqLowGain", "EQ Low Gain", -18.0f, 18.0f, 0.0f, 0.0f, " dB"));
    params.push_back (floatParam ("eqHighFreq", "EQ High Freq", 1200.0f, 18000.0f, 7200.0f, 6000.0f, " Hz"));
    params.push_back (floatParam ("eqHighGain", "EQ High Gain", -18.0f, 18.0f, 0.0f, 0.0f, " dB"));

    params.push_back (boolParam ("filterEnabled", "Filter Enabled", true));
    params.push_back (choiceParam ("filterType", "Filter Type", { "Multi", "Lowpass", "Highpass", "Bandpass" }, 0));
    params.push_back (floatParam ("filterCutoff", "Filter Cutoff", 20.0f, 20000.0f, 4200.0f, 1000.0f, " Hz"));
    params.push_back (floatParam ("filterRes", "Filter Resonance", 0.1f, 8.0f, 1.2f));
    params.push_back (floatParam ("filterDrive", "Filter Drive", 0.0f, 18.0f, 2.5f, 0.0f, " dB"));
    params.push_back (floatParam ("filterKeytrack", "Filter Keytrack", 0.0f, 1.0f, 0.0f));
    params.push_back (floatParam ("filterMix", "Filter Mix", 0.0f, 1.0f, 1.0f));

    params.push_back (boolParam ("chorusEnabled", "Chorus Enabled", true));
    params.push_back (floatParam ("chorusRate", "Chorus Rate", 0.05f, 8.0f, 0.7f, 1.0f, " Hz"));
    params.push_back (floatParam ("chorusDepth", "Chorus Depth", 0.0f, 1.0f, 0.45f));
    params.push_back (floatParam ("chorusFeedback", "Chorus Feedback", -0.95f, 0.95f, 0.12f));
    params.push_back (floatParam ("chorusMix", "Chorus Mix", 0.0f, 1.0f, 0.35f));

    params.push_back (boolParam ("flangerEnabled", "Flanger Enabled", true));
    params.push_back (floatParam ("flangerRate", "Flanger Rate", 0.05f, 8.0f, 0.35f, 1.0f, " Hz"));
    params.push_back (floatParam ("flangerDepth", "Flanger Depth", 0.0f, 1.0f, 0.55f));
    params.push_back (floatParam ("flangerFeedback", "Flanger Feedback", -0.95f, 0.95f, 0.22f));
    params.push_back (floatParam ("flangerPhase", "Flanger Phase", 0.0f, 1.0f, 0.25f));
    params.push_back (floatParam ("flangerMix", "Flanger Mix", 0.0f, 1.0f, 0.28f));

    params.push_back (boolParam ("phaserEnabled", "Phaser Enabled", true));
    params.push_back (floatParam ("phaserRate", "Phaser Rate", 0.05f, 8.0f, 0.28f, 1.0f, " Hz"));
    params.push_back (floatParam ("phaserDepth", "Phaser Depth", 0.0f, 1.0f, 0.52f));
    params.push_back (floatParam ("phaserCenter", "Phaser Center", 180.0f, 6000.0f, 900.0f, 900.0f, " Hz"));
    params.push_back (floatParam ("phaserFeedback", "Phaser Feedback", -0.95f, 0.95f, 0.18f));
    params.push_back (floatParam ("phaserMix", "Phaser Mix", 0.0f, 1.0f, 0.32f));

    params.push_back (boolParam ("delayEnabled", "Delay Enabled", true));
    params.push_back (floatParam ("delayTime", "Delay Time", 1.0f, 1400.0f, 320.0f, 250.0f, " ms"));
    params.push_back (floatParam ("delayFeedback", "Delay Feedback", 0.0f, 0.95f, 0.32f));
    params.push_back (floatParam ("delayTone", "Delay Tone", 500.0f, 16000.0f, 7200.0f, 3000.0f, " Hz"));
    params.push_back (floatParam ("delayMix", "Delay Mix", 0.0f, 1.0f, 0.24f));

    params.push_back (boolParam ("reverbEnabled", "Reverb Enabled", true));
    params.push_back (choiceParam ("reverbMode", "Reverb Mode", { "Vintage", "Nitrous", "Basin" }, 0));
    params.push_back (floatParam ("reverbSize", "Reverb Size", 0.0f, 1.0f, 0.52f));
    params.push_back (floatParam ("reverbDamp", "Reverb Damp", 0.0f, 1.0f, 0.36f));
    params.push_back (floatParam ("reverbWidth", "Reverb Width", 0.0f, 1.0f, 0.8f));
    params.push_back (floatParam ("reverbMix", "Reverb Mix", 0.0f, 1.0f, 0.22f));

    params.push_back (boolParam ("convolveEnabled", "Convolve Enabled", true));
    params.push_back (choiceParam ("convolveIr", "Convolve IR", { "Room", "Plate", "Glass", "Reverse" }, 0));
    params.push_back (floatParam ("convolveLength", "Convolve Length", 0.0f, 1.0f, 0.42f));
    params.push_back (floatParam ("convolveTone", "Convolve Tone", 500.0f, 16000.0f, 6400.0f, 3000.0f, " Hz"));
    params.push_back (floatParam ("convolveWidth", "Convolve Width", 0.0f, 2.0f, 1.0f));
    params.push_back (floatParam ("convolveMix", "Convolve Mix", 0.0f, 1.0f, 0.18f));

    params.push_back (boolParam ("utilityEnabled", "Utility Enabled", true));
    params.push_back (floatParam ("utilityGain", "Utility Gain", -24.0f, 24.0f, 0.0f, 0.0f, " dB"));
    params.push_back (floatParam ("utilityPan", "Utility Pan", -1.0f, 1.0f, 0.0f));
    params.push_back (floatParam ("utilityBalance", "Utility Balance", -1.0f, 1.0f, 0.0f));
    params.push_back (floatParam ("utilityMix", "Utility Mix", 0.0f, 1.0f, 1.0f));

    params.push_back (boolParam ("bodeEnabled", "Bode Enabled", true));
    params.push_back (choiceParam ("bodeMode", "Bode Mode", { "Up", "Down", "Stereo", "Ring" }, 0));
    params.push_back (floatParam ("bodeShift", "Bode Shift", 0.1f, 2000.0f, 48.0f, 80.0f, " Hz"));
    params.push_back (floatParam ("bodeFine", "Bode Fine", -50.0f, 50.0f, 0.0f, 0.0f, " Hz"));
    params.push_back (floatParam ("bodeFeedback", "Bode Feedback", 0.0f, 0.95f, 0.08f));
    params.push_back (floatParam ("bodeMix", "Bode Mix", 0.0f, 1.0f, 0.18f));

    params.push_back (boolParam ("hyperEnabled", "Hyper Enabled", false));
    params.push_back (floatParam ("hyperVoices", "Hyper Voices", 1.0f, 8.0f, 4.0f));
    params.push_back (floatParam ("hyperDetune", "Hyper Detune", 0.0f, 1.0f, 0.25f));
    params.push_back (floatParam ("hyperWidth", "Hyper Width", 0.0f, 2.0f, 1.25f));
    params.push_back (floatParam ("hyperMix", "Hyper Mix", 0.0f, 1.0f, 0.22f));

    params.push_back (boolParam ("compressorEnabled", "Compressor Enabled", true));
    params.push_back (floatParam ("compressorThreshold", "Compressor Threshold", -60.0f, 0.0f, -18.0f, 0.0f, " dB"));
    params.push_back (floatParam ("compressorRatio", "Compressor Ratio", 1.0f, 20.0f, 4.0f));
    params.push_back (floatParam ("compressorAttack", "Compressor Attack", 0.1f, 100.0f, 8.0f, 10.0f, " ms"));
    params.push_back (floatParam ("compressorRelease", "Compressor Release", 5.0f, 700.0f, 120.0f, 80.0f, " ms"));
    params.push_back (floatParam ("compressorKnee", "Compressor Knee", 0.0f, 24.0f, 6.0f, 0.0f, " dB"));
    params.push_back (floatParam ("compressorMakeup", "Compressor Makeup", 0.0f, 24.0f, 3.0f, 0.0f, " dB"));
    params.push_back (floatParam ("compressorMix", "Compressor Mix", 0.0f, 1.0f, 0.85f));

    return { params.begin(), params.end() };
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new O2FxAudioProcessor();
}
