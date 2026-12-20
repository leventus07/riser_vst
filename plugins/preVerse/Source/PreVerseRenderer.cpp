#include "PreVerseRenderer.h"

namespace preverse
{

using namespace vibe;

// ---- Tuning (compared against the reference recordings, see notes/klang-abstimmung) ----
static constexpr double levelOffsetDb   = -6.0;   // riser peak vs. loudest part of the syllable
static constexpr double ceilingDb       = -1.0;   // never louder than this (dBFS)
static constexpr double edgeFadeSeconds = 0.002;  // fades at the selection edges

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

ReverbImpulse::Settings Renderer::impulseSettings (double lengthSeconds)
{
    // Longer = bigger room = darker tail.
    const double x = juce::jlimit (0.0, 1.0, (lengthSeconds - 0.5) / 4.5);

    ReverbImpulse::Settings s;
    s.lengthSeconds   = lengthSeconds;
    s.decaySeconds    = 1.3 * lengthSeconds;                              // lows/mids
    s.dampingHz       = OfflineFilters::expInterp (1050.0, 550.0, x);     // highs die faster
    s.dampingSlope    = 0.92;
    s.toneLowpassHz   = 6500.0;
    s.lowCutHz        = 150.0;
    s.attackSeconds   = 0.004;
    s.endFadeFraction = 0.12;
    s.stereoWidth     = 1.0;
    return s;
}

static void applyPhone (juce::AudioBuffer<float>& audio, double sampleRate)
{
    using OfflineFilters::Type;
    using OfflineFilters::expInterp;

    // Telephone band: the lows are cut, the highs open up towards the word (u = 1 is the
    // clip end). Measured against the reference: about -6 dB at 250 Hz, -10 dB at 160 Hz,
    // the high cut moves from ~2 kHz far from the word to ~7.5 kHz at the word.
    OfflineFilters::applyStatic (audio, sampleRate, Type::highpass, 340.0, 0.7, 1);
    OfflineFilters::apply (audio, sampleRate, Type::lowpass, [] (double u) { return expInterp (2200.0, 7500.0, u); }, 0.7071, 2);
}

static OfflineChorus::Settings chorusSettings()
{
    OfflineChorus::Settings s;
    s.voices        = 3;
    s.baseDelayMs   = 14.0;
    s.delaySpreadMs = 6.0;
    s.depthMs       = 1.8;
    s.rateHz        = 0.45;
    s.dryGain       = 0.75;
    s.wetGain       = 0.65;
    s.extendTail    = true;
    return s;
}

std::unique_ptr<RenderOutput> Renderer::render (const RenderInput& input, const Params& p,
                                                const ClipSession::AbortCheck& shouldAbort)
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

    const double lengthSeconds = lengthSecondsForPercent (p.lengthPercent);
    const bool chorus = p.character == Character::chorus;

    WetKey key;
    key.takeId = take.id;
    key.selStart = range.getStart();
    key.selEnd = range.getEnd();
    key.lengthSeconds = lengthSeconds;
    key.sampleRate = sr;
    key.chorus = chorus;

    if (! (key == wetKey))
    {
        wetKey = {};

        // 1. reverb impulse (cached per length)
        if (! juce::exactlyEqual (irLength, lengthSeconds) || ! juce::exactlyEqual (irSampleRate, sr))
        {
            impulse = ReverbImpulse::make (impulseSettings (lengthSeconds), sr);
            irLength = lengthSeconds;
            irSampleRate = sr;
            convolver = {};
        }

        if (shouldAbort && shouldAbort())
            return nullptr;

        // 2. the syllable, mono, with soft edges, reversed
        auto mono = Shaping::monoSum (take.audio, range);
        const int n = (int) mono.size();
        const int fade = juce::jmin (n / 2, juce::jmax (1, (int) (edgeFadeSeconds * sr)));
        for (int i = 0; i < fade; ++i)
        {
            const float g = (float) i / (float) fade;
            mono[(size_t) i] *= g;
            mono[(size_t) (n - 1 - i)] *= g;
        }

        std::reverse (mono.begin(), mono.end());

        // 3. reverb on the reversed syllable (wet only, no dry signal)
        if (! convolver.isPreparedFor (n))
            convolver.prepare (impulse, juce::jmax (n, (int) (1.0 * sr)));

        juce::AudioBuffer<float> wet;
        if (! convolver.process (mono.data(), n, wet, shouldAbort))
            return nullptr;

        if (chorus)
            OfflineChorus::process (wet, sr, chorusSettings());

        // 4. reverse again: the tail now swells up towards the word
        Shaping::reverse (wet);

        wetRiser = std::move (wet);
        referenceRms = Shaping::peakShortTermRms (take.audio, sr, range);
        wetKey = key;
    }

    if (shouldAbort && shouldAbort())
        return nullptr;

    auto out = std::make_unique<RenderOutput>();
    out->sampleRate = sr;
    out->audio.makeCopyOf (wetRiser);
    auto& audio = out->audio;

    if (p.character == Character::phone)
        applyPhone (audio, sr);

    Shaping::applyBuildCurve (audio, p.curve);

    if (p.tremolo)
        Shaping::applyTremolo (audio, sr, Shaping::noteSeconds (input.bpm, p.tremoloDenominator));

    Shaping::fadeIn (audio, (int) (0.005 * sr));
    Shaping::fadeOut (audio, (int) (0.0015 * sr));
    Shaping::matchLevel (audio, sr, referenceRms, levelOffsetDb, ceilingDb);

    out->fileDescription = characterName (p.character) + " " + juce::String (lengthSeconds, 1) + "s"
                         + (p.tremolo ? " Trem 1-" + juce::String (p.tremoloDenominator) : juce::String());
    return out;
}

} // namespace preverse
