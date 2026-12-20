#pragma once

namespace vibe
{

/** Offline chorus: a few slightly detuned copies (modulated delays) per side.
    Different LFO phases left and right make the sound wider and softer.
*/
struct OfflineChorus
{
    struct Settings
    {
        int    voices        = 3;
        double baseDelayMs   = 14.0;   ///< delay of the first voice
        double delaySpreadMs = 6.0;    ///< extra delay per further voice
        double depthMs       = 1.8;    ///< modulation depth (about +-10 cent at 0.45 Hz)
        double rateHz        = 0.45;   ///< LFO speed of the first voice
        double dryGain       = 0.75;
        double wetGain       = 0.65;
        bool   extendTail    = true;   ///< output gets longer by the maximum delay
    };

    static void process (juce::AudioBuffer<float>& buffer, double sampleRate, const Settings& settings);
};

} // namespace vibe
