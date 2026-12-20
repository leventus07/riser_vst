#pragma once

namespace vibe
{

/** One recorded take: what the plugin heard while INPUT was open
    (or an audio file that was dropped onto the plugin).
    Always stored as 2 channels. Immutable once shared.
*/
struct Take
{
    juce::AudioBuffer<float> audio;   // 2 channels
    double sampleRate = 0.0;
    juce::int64 id = 0;               // unique per take, used for render caches

    int getNumSamples() const noexcept       { return audio.getNumSamples(); }
    bool isEmpty() const noexcept            { return audio.getNumSamples() == 0 || sampleRate <= 0.0; }
    double getLengthSeconds() const noexcept { return sampleRate > 0.0 ? audio.getNumSamples() / sampleRate : 0.0; }

    /** Returns a fresh, process-wide unique id for a new take. */
    static juce::int64 makeNewId() noexcept
    {
        static std::atomic<juce::int64> counter { 0 };
        return ++counter;
    }

    /** Creates a take from any buffer (mono is duplicated to stereo, >2 channels are cut). */
    static std::shared_ptr<Take> fromBuffer (const juce::AudioBuffer<float>& source, int numSamples, double sampleRate)
    {
        auto take = std::make_shared<Take>();
        numSamples = juce::jlimit (0, source.getNumSamples(), numSamples);
        take->audio.setSize (2, numSamples);
        take->audio.clear();

        if (source.getNumChannels() > 0)
        {
            take->audio.copyFrom (0, 0, source, 0, 0, numSamples);
            take->audio.copyFrom (1, 0, source, juce::jmin (1, source.getNumChannels() - 1), 0, numSamples);
        }

        take->sampleRate = sampleRate;
        take->id = makeNewId();
        return take;
    }
};

using TakePtr = std::shared_ptr<const Take>;

/** Which part of the take the effect is built from, as a fraction 0..1 of the take length. */
struct Selection
{
    double start = 0.0;
    double end   = 1.0;

    bool operator== (const Selection& o) const noexcept { return juce::exactlyEqual (start, o.start) && juce::exactlyEqual (end, o.end); }
    bool operator!= (const Selection& o) const noexcept { return ! operator== (o); }

    Selection clamped (double minLength = 0.0) const noexcept
    {
        Selection s;
        s.start = juce::jlimit (0.0, 1.0, start);
        s.end   = juce::jlimit (0.0, 1.0, end);
        if (s.end < s.start) std::swap (s.start, s.end);
        if (s.end - s.start < minLength)
        {
            s.end = juce::jmin (1.0, s.start + minLength);
            s.start = juce::jmax (0.0, s.end - minLength);
        }
        return s;
    }

    juce::Range<int> toSamples (int totalSamples) const noexcept
    {
        auto a = juce::roundToInt (juce::jlimit (0.0, 1.0, start) * totalSamples);
        auto b = juce::roundToInt (juce::jlimit (0.0, 1.0, end) * totalSamples);
        return { juce::jmin (a, b), juce::jmax (a, b) };
    }
};

} // namespace vibe
