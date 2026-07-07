#include "StandaloneTransport.h"

StandaloneTransport::StandaloneTransport()
{
    formatManager.registerBasicFormats();
}

void StandaloneTransport::prepare (double playbackSampleRate)
{
    const juce::ScopedLock scopedLock (lock);
    outputSampleRate = juce::jmax (1.0, playbackSampleRate);
}

bool StandaloneTransport::loadFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));

    if (reader == nullptr)
        return false;

    juce::AudioBuffer<float> loaded (static_cast<int> (reader->numChannels),
                                     static_cast<int> (reader->lengthInSamples));

    reader->read (&loaded, 0, loaded.getNumSamples(), 0, true, true);

    const juce::ScopedLock scopedLock (lock);
    sourceBuffer.makeCopyOf (loaded);
    sourceSampleRate = reader->sampleRate;
    loadedFileName = file.getFileName();
    readPosition = 0;
    fileLoaded = true;
    playing = false;
    return true;
}

void StandaloneTransport::play()
{
    const juce::ScopedLock scopedLock (lock);

    if (fileLoaded)
    {
        if (readPosition >= sourceBuffer.getNumSamples())
            readPosition = 0;

        playing = true;
    }
}

void StandaloneTransport::stop()
{
    const juce::ScopedLock scopedLock (lock);
    playing = false;
    readPosition = 0;
}

bool StandaloneTransport::hasFile() const noexcept
{
    return fileLoaded.load();
}

bool StandaloneTransport::shouldRenderFile() const noexcept
{
    return fileLoaded.load() && playing.load();
}

void StandaloneTransport::renderNextBlock (juce::AudioBuffer<float>& destination)
{
    const juce::ScopedLock scopedLock (lock);
    destination.clear();

    if (! fileLoaded || ! playing)
        return;

    const auto samplesToCopy = juce::jmin (destination.getNumSamples(),
                                           sourceBuffer.getNumSamples() - readPosition);

    if (samplesToCopy <= 0)
    {
        playing = false;
        readPosition = 0;
        return;
    }

    for (int channel = 0; channel < destination.getNumChannels(); ++channel)
    {
        const auto sourceChannel = juce::jmin (channel, sourceBuffer.getNumChannels() - 1);
        destination.copyFrom (channel, 0, sourceBuffer, sourceChannel, readPosition, samplesToCopy);
    }

    readPosition += samplesToCopy;

    if (readPosition >= sourceBuffer.getNumSamples())
        playing = false;

    juce::ignoreUnused (outputSampleRate);
}

juce::AudioBuffer<float> StandaloneTransport::getSourceBufferCopy() const
{
    const juce::ScopedLock scopedLock (lock);
    return sourceBuffer;
}

bool StandaloneTransport::writeBufferToFile (const juce::File& destination,
                                             const juce::AudioBuffer<float>& buffer,
                                             double sampleRate) const
{
    if (buffer.getNumSamples() <= 0)
        return false;

    juce::WavAudioFormat format;
    destination.deleteFile();

    std::unique_ptr<juce::FileOutputStream> stream (destination.createOutputStream());
    if (stream == nullptr || ! stream->openedOk())
        return false;

    std::unique_ptr<juce::AudioFormatWriter> writer (
        format.createWriterFor (stream.release(),
                                sampleRate,
                                static_cast<unsigned int> (buffer.getNumChannels()),
                                24,
                                {},
                                0));

    if (writer == nullptr)
        return false;

    return writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
}

double StandaloneTransport::getSourceSampleRate() const noexcept
{
    return sourceSampleRate;
}

juce::String StandaloneTransport::getLoadedFileName() const
{
    const juce::ScopedLock scopedLock (lock);
    return loadedFileName;
}
