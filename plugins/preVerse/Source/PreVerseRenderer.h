#pragma once

#include <vibe_core/vibe_core.h>

namespace preverse
{

enum class Character { classic = 0, phone = 1, chorus = 2 };

/** All settings that change the sound. */
struct Params
{
    double lengthPercent = 50.0;        ///< main knob 0..100 %
    Character character = Character::classic;
    bool tremolo = false;
    int tremoloDenominator = 8;         ///< 8, 16, 32, 64
    double curve = 0.0;                 ///< build-up curve -1..1
};

/** Knob position -> length of the reverse reverb in seconds (0.5 .. 5 s). */
inline double lengthSecondsForPercent (double percent) noexcept
{
    return 0.5 + 4.5 * std::pow (juce::jlimit (0.0, 100.0, percent) / 100.0, 1.3);
}

juce::String characterName (Character c);

/** The preVerse sound: cut the syllable, reverse it, put a long reverb on it, reverse the
    result again. The reverb now swells up towards the word and stops right where the word
    begins. Character, build-up curve and tremolo shape the swell.

    Only used from one thread at a time (the render thread). Keeps caches so that turning
    the curve or tremolo does not redo the expensive reverb part.
*/
class Renderer
{
public:
    std::unique_ptr<vibe::RenderOutput> render (const vibe::RenderInput& input, const Params& params,
                                                const vibe::ClipSession::AbortCheck& shouldAbort = {});

    /** Tuning values, public so the command line tool and tests can see them. */
    static vibe::ReverbImpulse::Settings impulseSettings (double lengthSeconds);

private:
    struct WetKey
    {
        juce::int64 takeId = -1;
        int selStart = -1, selEnd = -1;
        double lengthSeconds = -1.0, sampleRate = -1.0;
        bool chorus = false;

        bool operator== (const WetKey& o) const noexcept
        {
            return takeId == o.takeId && selStart == o.selStart && selEnd == o.selEnd
                && juce::exactlyEqual (lengthSeconds, o.lengthSeconds)
                && juce::exactlyEqual (sampleRate, o.sampleRate) && chorus == o.chorus;
        }
    };

    // stage 1 cache: reverb impulse + its FFT
    double irLength = -1.0, irSampleRate = -1.0;
    vibe::OfflineConvolver convolver;
    juce::AudioBuffer<float> impulse;

    // stage 2 cache: the reversed reverb tail, before curve / tremolo / phone
    WetKey wetKey;
    juce::AudioBuffer<float> wetRiser;
    float referenceRms = 0.0f;
};

} // namespace preverse
