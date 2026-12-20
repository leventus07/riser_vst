#pragma once

namespace vibe
{

/** Small offline helpers shared by all clip generators: reversing, fades, the build-up
    curve, the tempo-synced tremolo and level matching.
*/
namespace Shaping
{
    void reverse (juce::AudioBuffer<float>& buffer);

    /** Raised-cosine fades. */
    void fadeIn  (juce::AudioBuffer<float>& buffer, int numSamples);
    void fadeOut (juce::AudioBuffer<float>& buffer, int numSamples);

    /** Mono sum (L+R)/2 of a sample range. */
    std::vector<float> monoSum (const juce::AudioBuffer<float>& buffer, juce::Range<int> range);

    //==============================================================================
    /** Build-up curve. curve = 0 keeps the natural swell, curve > 0 swells later,
        curve < 0 swells earlier. Gain in dB at position u (0 = clip start, 1 = clip end).
        The end points (u = 0 and u = 1) are never changed. */
    double buildCurveGainDb (double u, double curve, double rangeDb = 36.0) noexcept;

    void applyBuildCurve (juce::AudioBuffer<float>& buffer, double curve, double rangeDb = 36.0);

    /** Shape drawn in the UI (0 = bottom, 1 = top) for position u. */
    double buildCurveDisplay (double u, double curve) noexcept;

    /** Inverse of buildCurveDisplay at u = 0.5: which curve value puts the handle at height y. */
    double curveFromDisplayHeight (double yAtMiddle) noexcept;

    //==============================================================================
    /** Tremolo gain at position u (0..1 over the clip). The pulse peaks sit on the note grid,
        counted backwards from the clip end (the clip end lands on the word, i.e. on the beat).
        Depth and sharpness grow towards the end until the pulse gates. */
    double tremoloGain (double u, double secondsToEnd, double noteSeconds) noexcept;

    void applyTremolo (juce::AudioBuffer<float>& buffer, double sampleRate, double noteSeconds);

    /** Length of a note value (e.g. denominator 8 = 1/8) at a tempo. dotted x1.5, triplet x2/3. */
    double noteSeconds (double bpm, int denominator, bool dotted = false, bool triplet = false) noexcept;

    //==============================================================================
    /** Highest RMS over short windows (mono sum), linear. */
    float peakShortTermRms (const juce::AudioBuffer<float>& buffer, double sampleRate,
                            juce::Range<int> range, double windowSeconds = 0.05);

    float peakShortTermRms (const juce::AudioBuffer<float>& buffer, double sampleRate, double windowSeconds = 0.05);

    /** Scales the buffer so its loudest short-term RMS = referenceRms * offsetDb,
        then makes sure no sample peaks above ceilingDb. */
    void matchLevel (juce::AudioBuffer<float>& buffer, double sampleRate, float referenceRms,
                     double offsetDb, double ceilingDb);

    /** True if every sample is a finite number (no NaN / inf). */
    bool isFinite (const juce::AudioBuffer<float>& buffer);
}

} // namespace vibe
