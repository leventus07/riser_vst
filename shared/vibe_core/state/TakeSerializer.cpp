namespace vibe
{

juce::MemoryBlock TakeSerializer::encode (const Take& take)
{
    juce::MemoryBlock block;

    if (take.isEmpty())
        return block;

    {
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::MemoryOutputStream> (block, false);
        juce::FlacAudioFormat flac;
        const auto options = juce::AudioFormatWriterOptions{}
                                 .withSampleRate (take.sampleRate)
                                 .withNumChannels (2)
                                 .withBitsPerSample (24);

        auto writer = flac.createWriterFor (stream, options);
        if (writer == nullptr)
            return {};

        if (! writer->writeFromAudioSampleBuffer (take.audio, 0, take.getNumSamples()))
            return {};
    }   // writer flushes into `block` when it goes out of scope

    return block;
}

std::shared_ptr<Take> TakeSerializer::decode (const juce::MemoryBlock& data)
{
    if (data.getSize() == 0)
        return nullptr;

    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::AudioFormatReader> reader (
        flac.createReaderFor (new juce::MemoryInputStream (data, false), true));

    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
        return nullptr;

    const juce::int64 maxLength = (juce::int64) (reader->sampleRate * 60.0);
    const int length = (int) juce::jmin (reader->lengthInSamples, maxLength);
    juce::AudioBuffer<float> buffer ((int) juce::jmax (1u, reader->numChannels), length);

    if (! reader->read (&buffer, 0, length, 0, true, true))
        return nullptr;

    return Take::fromBuffer (buffer, length, reader->sampleRate);
}

} // namespace vibe
