#pragma once

namespace vibe
{

/** Finds syllable-like sound islands in a take.

    Same idea as the browser demo of the stutter reference: loudness in 5 ms blocks,
    everything above 7 % of the loudest block counts as sound, gaps shorter than 45 ms
    are merged, islands shorter than 40 ms are dropped, 12 ms margin on both sides.
*/
struct SyllableDetector
{
    struct Settings
    {
        double blockSeconds    = 0.005;
        double relThreshold    = 0.07;
        double mergeGapSeconds = 0.045;
        double minLenSeconds   = 0.040;
        double padSeconds      = 0.012;
    };

    /** Returns sample ranges, sorted by start. */
    static std::vector<juce::Range<int>> detect (const juce::AudioBuffer<float>& audio, double sampleRate,
                                                 const Settings& settings);

    static std::vector<juce::Range<int>> detect (const juce::AudioBuffer<float>& audio, double sampleRate)
    {
        return detect (audio, sampleRate, Settings{});
    }

    /** The default selection for a new take: the first syllable (or the whole take). */
    static Selection defaultSelection (const Take& take);

    /** Positions (0..1) the RAW handles snap to: syllable starts and ends. */
    static void snapPoints (const Take& take, std::vector<double>& starts, std::vector<double>& ends);
};

} // namespace vibe
