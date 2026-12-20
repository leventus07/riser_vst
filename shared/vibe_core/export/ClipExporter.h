#pragma once

namespace vibe
{

/** Writes rendered clips as 24-bit stereo WAV files for drag & drop.

    Files go to Documents/RISER/<plugin name> and are never overwritten or deleted,
    because the DAW keeps pointing at the file after the drop.
*/
class ClipExporter
{
public:
    explicit ClipExporter (juce::String pluginName);

    juce::File getRendersFolder() const;

    /** Writes the clip and returns the new file (or an invalid File on failure).
        description becomes part of the file name, e.g. "Classic 2.3s". */
    juce::File writeClip (const juce::AudioBuffer<float>& audio, double sampleRate, const juce::String& description) const;

    static bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio,
                          double sampleRate, int bitsPerSample = 24);

    static juce::String makeSafeFileName (const juce::String& name);

private:
    juce::String pluginName;
};

} // namespace vibe
