namespace vibe
{

ClipExporter::ClipExporter (juce::String name) : pluginName (std::move (name)) {}

juce::File ClipExporter::getRendersFolder() const
{
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                      .getChildFile ("RISER")
                      .getChildFile (pluginName);

    if (! folder.isDirectory() && ! folder.createDirectory())
        folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                     .getChildFile ("RISER " + pluginName);

    folder.createDirectory();
    return folder;
}

juce::String ClipExporter::makeSafeFileName (const juce::String& name)
{
    return juce::File::createLegalFileName (name).trim();
}

juce::File ClipExporter::writeClip (const juce::AudioBuffer<float>& audio, double sampleRate,
                                    const juce::String& description) const
{
    const auto folder = getRendersFolder();
    const auto stamp = juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S");
    const auto base = makeSafeFileName (pluginName + " " + stamp + (description.isNotEmpty() ? " " + description : juce::String()));

    auto file = folder.getChildFile (base + ".wav");
    for (int i = 2; file.exists() && i < 1000; ++i)
        file = folder.getChildFile (base + " (" + juce::String (i) + ").wav");

    if (! writeWav (file, audio, sampleRate, 24))
        return {};

    return file;
}

bool ClipExporter::writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio,
                             double sampleRate, int bitsPerSample)
{
    if (audio.getNumSamples() <= 0 || sampleRate <= 0.0)
        return false;

    file.deleteFile();

    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
    if (! static_cast<juce::FileOutputStream*> (stream.get())->openedOk())
        return false;

    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions{}
                             .withSampleRate (sampleRate)
                             .withNumChannels (2)
                             .withBitsPerSample (bitsPerSample);

    auto writer = wav.createWriterFor (stream, options);
    if (writer == nullptr)
        return false;

    // Always write stereo: duplicate mono clips.
    const float* chans[2] = { audio.getReadPointer (0),
                              audio.getReadPointer (juce::jmin (1, audio.getNumChannels() - 1)) };

    const bool ok = writer->writeFromFloatArrays (chans, 2, audio.getNumSamples());
    writer.reset();   // flushes and closes the file
    return ok;
}

} // namespace vibe
