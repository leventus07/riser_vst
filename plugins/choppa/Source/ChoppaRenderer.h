#pragma once

#include <vibe_core/vibe_core.h>
#include "ChoppaSettings.h"
#include "PitchShifter.h"
#include <map>
#include <set>

namespace choppa
{

/** The choppa sound: the chosen syllable is repeated on the note grid right before the word.

    Per repeat: TONE / ARP / OCTAVE pitch, TAPE stop or start, the BUILD volume and the bars,
    a short envelope, DIRT, PHONE and PAN. Two shared buses run under all repeats: WIDE
    (Haas, chorus, flanger or phaser) and SPACE (a reverse swell in front of the repeats, or
    a gated reverb). The clip ends exactly where the word starts.

    Only used from one thread at a time (the render thread). Keeps caches so that moving a knob
    does not redo the pitch analysis or the reverb impulse.
*/
class Renderer
{
public:
    std::unique_ptr<vibe::RenderOutput> render (const vibe::RenderInput& input, const Settings& settings,
                                                const vibe::ClipSession::AbortCheck& shouldAbort = {});

    /** The selection range the renderer uses for a take (same rule as in render()). */
    static juce::Range<int> syllableRange (const vibe::Take& take, const vibe::Selection& selection);

    /** Web Audio's ConvolverNode loudness normalisation for an impulse response. */
    static float impulseNormalisation (const juce::AudioBuffer<float>& impulse, double sampleRate);

    static juce::AudioBuffer<float> makeSpaceImpulse (double seconds, double decay, bool swell, double sampleRate);

private:
    struct VoiceKey
    {
        int pitchCents = 0, formantCents = 0, speedMilli = 1000;
        bool operator< (const VoiceKey& o) const noexcept
        {
            return std::tie (pitchCents, formantCents, speedMilli) < std::tie (o.pitchCents, o.formantCents, o.speedMilli);
        }
    };

    /** Left and right channel of a (shifted) syllable. */
    struct Stereo
    {
        std::vector<float> ch[2];
        size_t size() const noexcept { return ch[0].size(); }
    };

    const Stereo& voice (double pitchRatio, double formantRatio, double speed,
                         const vibe::ClipSession::AbortCheck& shouldAbort);

    static void renderWide (const Stereo& send, WideMode mode, double sampleRate, juce::AudioBuffer<float>& out);

    // source cache: the mono syllable and its pitch analysis
    juce::int64 takeId = -1;
    int selStart = -1, selEnd = -1;
    double sourceRate = 0.0;
    Stereo syllable;
    PitchShifter shifter;

    // shifted copies of the syllable. Only what the last render used is kept, and never more than
    // voiceCacheBudget bytes: a voice that does not fit goes into `scratch` (used right away).
    static constexpr size_t voiceCacheBudget = 96u * 1024u * 1024u;
    std::map<VoiceKey, Stereo> voices;
    std::set<VoiceKey> usedVoices;
    size_t voiceBytes = 0;
    Stereo scratch;

    static size_t bytesOf (const Stereo& v) noexcept   { return 2 * v.size() * sizeof (float); }
    void dropUnusedVoices();

    // SPACE impulse + one convolver per side (left send -> left IR, right send -> right IR)
    juce::String impulseKey;
    juce::AudioBuffer<float> impulse;
    vibe::OfflineConvolver convolvers[2];
};

} // namespace choppa
