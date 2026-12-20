#pragma once

namespace vibe
{

/** Filters for offline rendering. Cutoffs may change over the clip: they are given as a
    function of the position u (0 = clip start, 1 = clip end).
*/
namespace OfflineFilters
{
    enum class Type { lowpass, highpass, bandpass };

    using CutoffCurve = std::function<double (double u)>;

    /** Topology-preserving state variable filter (stable when the cutoff moves). */
    struct SVF
    {
        double ic1 = 0.0, ic2 = 0.0;

        void reset() noexcept { ic1 = ic2 = 0.0; }

        inline double process (double x, double g, double k, Type type) noexcept
        {
            const double a1 = 1.0 / (1.0 + g * (g + k));
            const double a2 = g * a1;
            const double a3 = g * a2;
            const double v3 = x - ic2;
            const double v1 = a1 * ic1 + a2 * v3;
            const double v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1;
            ic2 = 2.0 * v2 - ic2;

            switch (type)
            {
                case Type::lowpass:  return v2;
                case Type::highpass: return x - k * v1 - v2;
                case Type::bandpass: return v1;
            }

            return v2;
        }
    };

    /** Applies `stages` cascaded SVFs (12 dB/oct each for LP/HP) to every channel. */
    void apply (juce::AudioBuffer<float>& buffer, double sampleRate, Type type,
                const CutoffCurve& cutoff, double q = 0.7071, int stages = 1);

    /** Same as apply(), but with a fixed cutoff. */
    void applyStatic (juce::AudioBuffer<float>& buffer, double sampleRate, Type type,
                      double cutoffHz, double q = 0.7071, int stages = 1);

    /** Peak / bell EQ (RBJ biquad), fixed. */
    void applyPeak (juce::AudioBuffer<float>& buffer, double sampleRate, double freqHz, double q, double gainDb);

    /** Exponential (log-frequency) interpolation between two frequencies. */
    inline double expInterp (double fromHz, double toHz, double u) noexcept
    {
        return fromHz * std::pow (toHz / fromHz, juce::jlimit (0.0, 1.0, u));
    }
}

} // namespace vibe
