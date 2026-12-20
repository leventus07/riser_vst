#pragma once

namespace vibe
{

/** Builds a synthetic stereo reverb impulse response.

    The tail is made in the frequency domain, frame by frame: every frequency decays at its
    own speed (highs die away much faster than lows, like in a real room), the phases are
    random (dense, smooth noise without metallic ringing), left and right use different
    random phases (wide stereo). Same settings + same seed = identical IR, so re-renders
    are stable.
*/
struct ReverbImpulse
{
    struct Settings
    {
        double lengthSeconds    = 2.3;     ///< total length of the tail
        double decaySeconds     = 3.0;     ///< RT60 of lows and mids
        double dampingHz        = 850.0;   ///< above this the decay gets faster ...
        double dampingSlope     = 0.8;     ///< ... RT(f) = RT * (f / dampingHz)^-slope
        double toneLowpassHz    = 6500.0;  ///< gentle static high cut (softened highs)
        double lowCutHz         = 150.0;   ///< highpass, removes rumble
        double attackSeconds    = 0.004;   ///< soft onset
        double endFadeFraction  = 0.12;    ///< fade to silence over the last part of the tail
        double stereoWidth      = 1.0;     ///< 0 = mono, 1 = fully decorrelated L/R
        juce::uint32 seed       = 0x51CE5EEDu;
    };

    static juce::AudioBuffer<float> make (const Settings& settings, double sampleRate);

    /** Decay time (RT60) of one frequency for these settings. */
    static double decayAt (const Settings& settings, double frequencyHz) noexcept;
};

} // namespace vibe
