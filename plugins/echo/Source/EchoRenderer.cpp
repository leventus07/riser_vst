#include "EchoRenderer.h"

namespace echo
{

using namespace vibe;

// ---- Tuning (compared against the REPLIC8 reference recordings, see notes/vst-plugins/04-...) ----
static constexpr double levelOffsetDb   = -5.0;    // closest echo vs. loudest part of the syllable
static constexpr double ceilingDb       = -1.0;    // never louder than this (dBFS)
static constexpr double edgeFadeSeconds = 0.002;   // fades at the selection edges
static constexpr double endFadeSeconds  = 0.0015;  // the clip is cut right at the word

double stepSeconds (double bpm, int gridDenominator, Feel feel) noexcept
{
    return Shaping::noteSeconds (bpm, gridDenominator, feel == Feel::dotted, feel == Feel::triplet);
}

/** Repeats that fit into maxClipSeconds (only matters at absurdly slow tempos). */
static int effectiveRepeats (int repeats, double step) noexcept
{
    repeats = juce::jlimit (minRepeats, maxRepeats, repeats);
    while (repeats > 1 && repeats * step > Renderer::maxClipSeconds)
        --repeats;
    return repeats;
}

static double cappedStep (double bpm, int gridDenominator, Feel feel) noexcept
{
    return juce::jmin (stepSeconds (bpm, gridDenominator, feel), Renderer::maxClipSeconds / minRepeats);
}

double clipSeconds (const Params& p, double bpm) noexcept
{
    const double step = cappedStep (bpm, p.gridDenominator, p.feel);
    return effectiveRepeats (p.repeats, step) * step;
}

juce::String characterName (Character c)
{
    switch (c)
    {
        case Character::classic: return "Classic";
        case Character::phone:   return "Phone";
        case Character::chorus:  return "Chorus";
    }

    return "Classic";
}

juce::String gridName (int gridDenominator, Feel feel)
{
    auto s = "1-" + juce::String (gridDenominator);
    if (feel == Feel::dotted)  s << " dot";
    if (feel == Feel::triplet) s << " trip";
    return s;
}

//==============================================================================
static double distanceFromWord (int k, int repeats) noexcept
{
    return repeats > 1 ? juce::jlimit (0.0, 1.0, (double) (k - 1) / (repeats - 1)) : 0.0;   // 0 = at the word, 1 = farthest
}

double Renderer::rangeDb (int repeats) noexcept
{
    // Reference: 5 repeats ~ 26 dB, 7 repeats ~ 26 dB, 11 repeats ~ 33 dB from the
    // farthest to the closest echo. A long run starts a bit further back.
    return 18.0 + 1.3 * juce::jlimit (minRepeats, maxRepeats, repeats);
}

double Renderer::echoGainDb (int k, int repeats, double curve) noexcept
{
    if (repeats <= 1)
        return 0.0;

    const double range = rangeDb (repeats);
    const double v = distanceFromWord (k, repeats);

    // Natural: the same dB step from echo to echo (like a delay with fixed feedback).
    // The curve bends it exactly like the preVerse build-up curve.
    return -range * v + Shaping::buildCurveGainDb (1.0 - v, curve, range);
}

double Renderer::pingPongPan (int k, int repeats) noexcept
{
    // Reference: the farthest echo sits ~14 dB louder on its side (= 0.75). REPLIC8 says the
    // echoes "close in on the word", so the ones next to it sit a bit closer to the middle.
    const double width = 0.55 + 0.2 * distanceFromWord (k, repeats);

    // "left, right, left" in playing order: the first (farthest) echo is on the left
    return ((repeats - k) % 2 == 0 ? -1.0 : 1.0) * width;
}

double Renderer::pingPongRightDelaySeconds (int k, int repeats) noexcept
{
    // Measured in the REPLIC8 ping-pong example: the right channel of every echo comes a
    // little late, ~0.8 ms far away and ~0.35 ms next to the word. That small time offset is
    // what makes its ping-pong sound so wide; without it ours sounded clearly narrower.
    return (0.35 + 0.45 * distanceFromWord (k, repeats)) * 0.001;
}

//==============================================================================
static void applyColour (juce::AudioBuffer<float>& audio, double sr, Character character)
{
    using OfflineFilters::Type;

    switch (character)
    {
        case Character::classic:
            // clean repeats with slightly softened highs (measured: ~-6 dB at 3.4 kHz, ~-10 dB at 6 kHz)
            OfflineFilters::applyStatic (audio, sr, Type::highpass, 170.0, 0.7071, 1);
            OfflineFilters::applyStatic (audio, sr, Type::lowpass, 3400.0, 0.5, 1);
            break;

        case Character::chorus:
            // a little brighter than classic, the chorus itself softens the highs
            OfflineFilters::applyStatic (audio, sr, Type::highpass, 110.0, 0.7071, 1);
            OfflineFilters::applyStatic (audio, sr, Type::lowpass, 5000.0, 0.5, 1);
            break;

        case Character::phone:
            // the moving low-pass comes later, on the finished clip
            OfflineFilters::applyStatic (audio, sr, Type::highpass, 400.0, 0.7071, 1);
            break;
    }
}

static void applyPhoneBand (juce::AudioBuffer<float>& audio, double sr)
{
    // Telephone band that opens up towards the word (u = 1 is the clip end): far away the
    // highs are gone above ~1.1 kHz, the echo next to the word reaches ~2.6 kHz.
    OfflineFilters::apply (audio, sr, OfflineFilters::Type::lowpass,
                           [] (double u) { return OfflineFilters::expInterp (1100.0, 2600.0, u); }, 0.7071, 1);
}

static OfflineChorus::Settings chorusSettings()
{
    OfflineChorus::Settings s;
    s.voices        = 3;
    s.baseDelayMs   = 12.0;
    s.delaySpreadMs = 5.0;
    s.depthMs       = 3.0;     // about +-10 cent at 0.35 Hz
    s.rateHz        = 0.35;
    s.dryGain       = 0.5;     // less of the (centred) dry signal = wider
    s.wetGain       = 1.0;
    s.extendTail    = false;   // the clip must still end exactly on the word
    return s;
}

std::unique_ptr<RenderOutput> Renderer::render (const RenderInput& input, const Params& p,
                                                const ClipSession::AbortCheck& shouldAbort) const
{
    if (input.take == nullptr || input.take->isEmpty())
        return nullptr;

    const auto& take = *input.take;
    const double sr = take.sampleRate;
    const int total = take.getNumSamples();

    auto range = input.selection.toSamples (total);
    const int minLen = juce::jmax (16, (int) (0.01 * sr));
    if (range.getLength() < minLen)
        range = juce::Range<int> (range.getStart(), range.getStart() + minLen).getIntersectionWith ({ 0, total });
    if (range.getLength() < 2)
        range = { 0, total };

    const double step = cappedStep (input.bpm, p.gridDenominator, p.feel);
    const int repeats = effectiveRepeats (p.repeats, step);
    const int clipLen = juce::jmax (1, juce::roundToInt (repeats * step * sr));

    // 1. the syllable, stereo, with soft edges
    const int n = range.getLength();
    juce::AudioBuffer<float> syllable (2, n);
    const int takeChannels = take.audio.getNumChannels();
    for (int ch = 0; ch < 2; ++ch)
        syllable.copyFrom (ch, 0, take.audio, juce::jmin (ch, takeChannels - 1), range.getStart(), n);

    const int edge = juce::jmin (n / 2, juce::jmax (1, (int) (edgeFadeSeconds * sr)));
    Shaping::fadeIn (syllable, edge);
    Shaping::fadeOut (syllable, edge);

    applyColour (syllable, sr, p.character);

    if (p.pingPong)
    {
        // ping-pong places each echo itself, so it starts from the mono sum
        syllable.addFrom (0, 0, syllable, 1, 0, n);
        syllable.applyGain (0, 0, n, 0.5f);
        syllable.copyFrom (1, 0, syllable, 0, 0, n);
    }

    if (shouldAbort && shouldAbort())
        return nullptr;

    // 2. the echoes: copy k starts k steps before the clip end (= the word)
    auto out = std::make_unique<RenderOutput>();
    out->sampleRate = sr;
    auto& audio = out->audio;
    audio.setSize (2, clipLen);
    audio.clear();

    for (int k = 1; k <= repeats; ++k)
    {
        const int start = juce::jmax (0, clipLen - juce::roundToInt (k * step * sr));
        const int len = juce::jmin (n, clipLen - start);
        if (len <= 0)
            continue;

        const auto gain = (float) juce::Decibels::decibelsToGain (echoGainDb (k, repeats, p.curve), -200.0);
        float gl = gain, gr = gain;
        int rightStart = start;

        if (p.pingPong)
        {
            // constant power, unity in the middle
            const double angle = (pingPongPan (k, repeats) + 1.0) * juce::MathConstants<double>::pi * 0.25;
            gl = (float) (gain * std::cos (angle) * juce::MathConstants<double>::sqrt2);
            gr = (float) (gain * std::sin (angle) * juce::MathConstants<double>::sqrt2);
            rightStart += juce::roundToInt (pingPongRightDelaySeconds (k, repeats) * sr);
        }

        audio.addFrom (0, start, syllable, 0, 0, len, gl);

        const int rightLen = juce::jmin (n, clipLen - rightStart);
        if (rightLen > 0)
            audio.addFrom (1, rightStart, syllable, 1, 0, rightLen, gr);

        if (shouldAbort && (k & 3) == 0 && shouldAbort())
            return nullptr;
    }

    // 3. the parts that change over the clip or need the whole run
    if (p.character == Character::phone)
        applyPhoneBand (audio, sr);
    else if (p.character == Character::chorus)
        OfflineChorus::process (audio, sr, chorusSettings());

    if (shouldAbort && shouldAbort())
        return nullptr;

    Shaping::fadeIn (audio, (int) (0.001 * sr));
    Shaping::fadeOut (audio, (int) (endFadeSeconds * sr));

    const float referenceRms = Shaping::peakShortTermRms (take.audio, sr, range);
    Shaping::matchLevel (audio, sr, referenceRms, levelOffsetDb, ceilingDb);

    out->fileDescription = characterName (p.character) + " " + juce::String (repeats) + "x "
                         + gridName (p.gridDenominator, p.feel) + (p.pingPong ? " PingPong" : "");
    return out;
}

} // namespace echo
