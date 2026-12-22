#pragma once

#include <vibe_core/vibe_core.h>

namespace echo
{

enum class Character { classic = 0, phone = 1, chorus = 2 };

/** Straight notes, dotted (x 1.5) or triplets (x 2/3). */
enum class Feel { straight = 0, dotted = 1, triplet = 2 };

inline constexpr int minRepeats = 2, maxRepeats = 14, defaultRepeats = 8;

/** Grid choices of the GRID row (note denominators). */
inline constexpr int gridDenominators[] = { 2, 4, 8, 16, 32, 64 };
inline constexpr int defaultGridIndex = 2;   // 1/8

/** All settings that change the sound. */
struct Params
{
    int repeats = defaultRepeats;       ///< number of echoes in the clip (2 .. 14)
    int gridDenominator = 8;            ///< 2, 4, 8, 16, 32, 64
    Feel feel = Feel::straight;
    Character character = Character::classic;
    bool pingPong = false;
    double curve = 0.0;                 ///< build-up curve -1..1
};

/** Distance between two echoes in seconds. */
double stepSeconds (double bpm, int gridDenominator, Feel feel) noexcept;

/** Length of the clip: repeats x step. */
double clipSeconds (const Params& p, double bpm) noexcept;

/** Knob position 0..100 % of the original plugin -> repeats (2 .. 14). Kept for reference. */
inline int repeatsForPercent (double percent) noexcept
{
    return juce::roundToInt (2.0 + 12.0 * juce::jlimit (0.0, 100.0, percent) / 100.0);
}

juce::String characterName (Character c);
juce::String gridName (int gridDenominator, Feel feel);   ///< e.g. "1-8", "1-8 dot", "1-4 trip"

/** The echo sound: a reverse delay riser.

    The classic studio trick is: cut the syllable, reverse it, put a delay with many
    repeats on it, reverse the result again. What comes out are forward copies of the
    syllable on the tempo grid BEFORE the word, getting louder towards it. This renderer
    builds exactly that result directly: echo k (k = 1 is the one closest to the word)
    starts k grid steps before the end of the clip. The end of the clip belongs on the
    start of the word, so the last echo sits one step before the word.

    Only used from one thread at a time (the render thread).
*/
class Renderer
{
public:
    std::unique_ptr<vibe::RenderOutput> render (const vibe::RenderInput& input, const Params& params,
                                                const vibe::ClipSession::AbortCheck& shouldAbort = {}) const;

    //==============================================================================
    // Tuning values, public so the command line tool and the tests can see them.

    /** Level difference between the echo closest to the word and the farthest one (dB). */
    static double rangeDb (int repeats) noexcept;

    /** Gain of echo k (1 = closest to the word, 0 dB) in dB, bent by the build-up curve. */
    static double echoGainDb (int k, int repeats, double curve) noexcept;

    /** Ping-pong position of echo k: -1 = left, +1 = right. Starts left (farthest echo),
        wide far away, a bit closer to the middle at the word. */
    static double pingPongPan (int k, int repeats) noexcept;

    /** Ping-pong: how much later the right channel of echo k starts (seconds). */
    static double pingPongRightDelaySeconds (int k, int repeats) noexcept;

    /** Longest clip we render (very slow tempo with 14 x 1/2 dotted). */
    static constexpr double maxClipSeconds = 60.0;
};

} // namespace echo
