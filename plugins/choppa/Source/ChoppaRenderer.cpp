#include "ChoppaRenderer.h"
#include "ChoppaDsp.h"

namespace choppa
{

using namespace vibe;

// ---- Tuning ------------------------------------------------------------------------------
static constexpr double outputCeiling   = 0.85;    // -1.4 dBFS, like the reference
static constexpr double attackSeconds   = 0.003;   // envelope of every repeat
static constexpr double releaseSeconds  = 0.008;
static constexpr double sendFadeSeconds = 0.002;   // soft edges of the reverb sends

juce::Range<int> Renderer::syllableRange (const Take& take, const Selection& selection)
{
    const int total = take.getNumSamples();
    auto range = selection.toSamples (total);
    const int minLen = juce::jmax (16, (int) (0.02 * take.sampleRate));

    if (range.getLength() < minLen)
        range = juce::Range<int> (range.getStart(), range.getStart() + minLen).getIntersectionWith ({ 0, total });
    if (range.getLength() < 2)
        range = { 0, total };

    return range;
}

float Renderer::impulseNormalisation (const juce::AudioBuffer<float>& ir, double sampleRate)
{
    // Same rule as the ConvolverNode of the browser (normalize = true): RMS power -> calibrated gain.
    const int n = ir.getNumSamples();
    const int channels = ir.getNumChannels();
    if (n == 0 || channels == 0)
        return 1.0f;

    double power = 0.0;
    for (int ch = 0; ch < channels; ++ch)
    {
        const float* d = ir.getReadPointer (ch);
        for (int i = 0; i < n; ++i)
            power += (double) d[i] * d[i];
    }

    power = std::sqrt (power / ((double) channels * n));
    if (! std::isfinite (power) || power < 0.000125)
        power = 0.000125;

    double scale = 1.0 / power;
    scale *= std::pow (10.0, -58.0 * 0.05);

    // The browser scales by 44100 / rate. For a noise impulse that is longer at a higher
    // rate this makes the reverb 3 dB quieter at 96 kHz than at 48 kHz. choppa keeps the
    // browser's level at 48 kHz (where it was compared with the demo) at every rate.
    scale *= (44100.0 / 48000.0) * std::sqrt (48000.0 / sampleRate);
    return (float) scale;
}

juce::AudioBuffer<float> Renderer::makeSpaceImpulse (double seconds, double decay, bool swell, double sampleRate)
{
    const int n = juce::jmax (64, (int) std::floor (seconds * sampleRate));
    juce::AudioBuffer<float> ir (2, n);

    for (int ch = 0; ch < 2; ++ch)
    {
        SeededRandom random (71 + ch);
        float* d = ir.getWritePointer (ch);

        for (int i = 0; i < n; ++i)
        {
            const double x = (double) i / n;
            // RISER: noise that swells up to its end. GATE: an ordinary decaying tail.
            const double env = swell ? std::pow (x, 2.6) : std::exp (-x * decay);
            d[i] = (float) ((2.0 * random.next() - 1.0) * env);
        }
    }

    ir.applyGain (impulseNormalisation (ir, sampleRate));
    return ir;
}

//==============================================================================
const Renderer::Stereo& Renderer::voice (double pitchRatio, double formantRatio, double speed,
                                         const ClipSession::AbortCheck& shouldAbort)
{
    VoiceKey key;
    key.pitchCents = juce::roundToInt (1200.0 * std::log2 (pitchRatio));
    key.formantCents = juce::roundToInt (1200.0 * std::log2 (formantRatio));
    key.speedMilli = speed > 1.05 ? juce::roundToInt (speed * 1000.0) : 1000;

    if (key.pitchCents == 0 && key.formantCents == 0 && key.speedMilli == 1000)
        return syllable;

    if (auto it = voices.find (key); it != voices.end())
    {
        usedVoices.insert (key);
        return it->second;
    }

    Stereo v;
    const bool shift = key.pitchCents != 0 || key.formantCents != 0;

    if (shift && ! shifter.isAnalysed())
    {
        std::vector<float> mono (syllable.size());
        for (size_t i = 0; i < mono.size(); ++i)
            mono[i] = 0.5f * (syllable.ch[0][i] + syllable.ch[1][i]);
        shifter.analyse (mono, sourceRate, shouldAbort);

        // stopped half way (a knob moved): this render is thrown away, cache nothing unshifted
        if (! shifter.isAnalysed())
            return syllable;
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        v.ch[ch] = shift ? shifter.process (syllable.ch[ch], pitchRatio, formantRatio) : syllable.ch[ch];

        if (key.speedMilli != 1000)
            Dsp::antiAlias (v.ch[ch], sourceRate, speed);
    }

    const size_t bytes = bytesOf (v);

    if (voiceBytes + bytes > voiceCacheBudget)
        dropUnusedVoices();

    if (voiceBytes + bytes > voiceCacheBudget)
    {
        // very long syllable with many different pitches: use it once, keep nothing
        scratch = std::move (v);
        return scratch;
    }

    voiceBytes += bytes;
    usedVoices.insert (key);
    return voices.emplace (key, std::move (v)).first->second;
}

void Renderer::dropUnusedVoices()
{
    for (auto it = voices.begin(); it != voices.end();)
    {
        if (usedVoices.count (it->first) == 0)
        {
            voiceBytes -= bytesOf (it->second);
            it = voices.erase (it);
        }
        else
        {
            ++it;
        }
    }
}

//==============================================================================
void Renderer::renderWide (const Stereo& send, WideMode mode, double sr, juce::AudioBuffer<float>& out)
{
    const int n = juce::jmin ((int) send.size(), out.getNumSamples());
    float* left = out.getWritePointer (0);
    float* right = out.getWritePointer (1);
    const double twoPi = juce::MathConstants<double>::twoPi;

    if (mode == WideMode::phaser)
    {
        // 4 allpass stages swept by a slow LFO, panned to one side, the plain signal to the other
        Dsp::Biquad stages[2][4];
        const auto wetPan = Dsp::PanMatrix::forPan (0.55);
        const auto dryPan = Dsp::PanMatrix::forPan (-0.55);

        for (int i = 0; i < n; ++i)
        {
            if ((i & 7) == 0)
            {
                const double lfo = std::sin (twoPi * 1.4 * i / sr);
                for (int s = 0; s < 4; ++s)
                    for (int ch = 0; ch < 2; ++ch)
                        stages[ch][s].set (Dsp::Biquad::Type::allpass, sr, juce::jmax (20.0, 700.0 + 380.0 * s + 520.0 * lfo), 0.8);
            }

            const float xl = send.ch[0][(size_t) i], xr = send.ch[1][(size_t) i];
            double yl = xl, yr = xr;
            for (int s = 0; s < 4; ++s)
            {
                yl = stages[0][s].process (yl);
                yr = stages[1][s].process (yr);
            }

            const float wl = (float) (0.9 * yl), wr = (float) (0.9 * yr);
            left[i]  += wetPan.left (wl, wr)  + dryPan.left (xl, xr);
            right[i] += wetPan.right (wl, wr) + dryPan.right (xl, xr);
        }

        return;
    }

    // WIDE: two short delays (Haas). CHORUS: modulated. FLANGER: very short, modulated, feedback.
    double base = 0.013, depth = 0.0, rate = 0.0, feedback = 0.0;
    if (mode == WideMode::chorus)  { base = 0.021;  depth = 0.0045; rate = 0.7; }
    if (mode == WideMode::flanger) { base = 0.0032; depth = 0.0026; rate = 0.32; feedback = 0.62; }

    // The browser runs a feedback loop one processing block late: what goes back into the delay is
    // the delay output from 128 samples earlier (on top of the delay time). Measured in Chromium:
    // 1 ms delay + feedback -> echoes 1 ms, then every 1 ms + 128 samples. FLANGER copies that,
    // so the comb filter sits where it does in the original.
    constexpr int blockDelay = 128;
    const int bufferSize = (int) std::ceil ((base * 1.45 + depth + 0.01) * sr) + 8;

    for (int side = 0; side < 2; ++side)
    {
        // one delay per side (both channels of the send), then hard left / hard right
        const auto pan = Dsp::PanMatrix::forPan (side == 0 ? -1.0 : 1.0);
        const double delay0 = base * (side == 0 ? 1.0 : 1.45);
        const double sign = side == 0 ? 1.0 : -1.0;
        std::vector<float> line[2] = { std::vector<float> ((size_t) bufferSize, 0.0f), std::vector<float> ((size_t) bufferSize, 0.0f) };
        std::vector<float> history[2];
        if (feedback > 0.0)
            for (auto& h : history)
                h.assign ((size_t) n, 0.0f);
        int write = 0;

        for (int i = 0; i < n; ++i)
        {
            // linear interpolation like the browser's delay; never closer than one sample
            const double d = juce::jmax (1.0 / sr, delay0 + sign * depth * std::sin (twoPi * rate * i / sr));
            double readPos = write - d * sr;
            while (readPos < 0.0)
                readPos += bufferSize;

            const int r0 = (int) readPos;
            const float frac = (float) (readPos - r0);
            float y[2];

            for (int ch = 0; ch < 2; ++ch)
            {
                const auto& l = line[ch];
                y[ch] = (1.0f - frac) * l[(size_t) (r0 % bufferSize)] + frac * l[(size_t) ((r0 + 1) % bufferSize)];

                float in = send.ch[ch][(size_t) i];
                if (feedback > 0.0)
                {
                    if (i >= blockDelay)
                        in += (float) feedback * history[ch][(size_t) (i - blockDelay)];
                    history[ch][(size_t) i] = y[ch];
                }

                line[ch][(size_t) write] = in;
            }

            write = (write + 1) % bufferSize;

            const float yl = 0.85f * y[0], yr = 0.85f * y[1];
            left[i]  += pan.left (yl, yr);
            right[i] += pan.right (yl, yr);
        }
    }
}

//==============================================================================
std::unique_ptr<RenderOutput> Renderer::render (const RenderInput& input, const Settings& s,
                                                const ClipSession::AbortCheck& shouldAbort)
{
    if (input.take == nullptr || input.take->isEmpty())
        return nullptr;

    const auto& take = *input.take;
    const double sr = take.sampleRate;
    const auto range = syllableRange (take, input.selection);

    // 1. the syllable (stereo, like the recording) + caches
    if (take.id != takeId || range.getStart() != selStart || range.getEnd() != selEnd || ! juce::exactlyEqual (sr, sourceRate))
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            const int src = juce::jmin (ch, take.audio.getNumChannels() - 1);
            const float* d = take.audio.getReadPointer (src, range.getStart());
            syllable.ch[ch].assign (d, d + range.getLength());
        }

        shifter.reset();
        voices.clear();
        voiceBytes = 0;
        takeId = take.id;
        selStart = range.getStart();
        selEnd = range.getEnd();
        sourceRate = sr;
    }

    usedVoices.clear();
    scratch = {};

    const double syllableSeconds = (double) syllable.size() / sr;
    const auto layout = makeLayout (s, input.bpm, syllableSeconds);
    const auto values = makeRepeatValues (s, layout.count);
    const int total = juce::jmax (64, (int) std::ceil (layout.total * sr));

    auto out = std::make_unique<RenderOutput>();
    out->sampleRate = sr;
    out->audio.setSize (2, total);
    out->audio.clear();
    float* outL = out->audio.getWritePointer (0);
    float* outR = out->audio.getWritePointer (1);

    Stereo wideSend, spaceSend;
    for (int ch = 0; ch < 2; ++ch)
    {
        if (s.on[wide])  wideSend.ch[ch].assign ((size_t) total, 0.0f);
        if (s.on[space]) spaceSend.ch[ch].assign ((size_t) total, 0.0f);
    }

    const bool riser = s.spaceMode == SpaceMode::riser;
    const double sendOffset = s.on[space] && riser ? layout.lead : 0.0;
    const double firstHit = layout.firstHitTime();
    const bool gateTail = s.on[space] && ! riser && s.spaceSize == SpaceSize::huge;

    struct GateSpan { double start, end; };
    std::vector<GateSpan> gateSpans;

    Stereo note;

    // reads a voice at a speed (with an optional tape ramp) into `dest`
    auto readVoice = [&] (const Stereo& src, double speed, double noteLen, bool tapeOn, float gain, Stereo& dest)
    {
        const int len = (int) dest.size();
        const int srcLen = (int) src.size();
        const double limit = juce::jmin ((double) srcLen, noteLen * speed * sr);
        const double tapeTime = noteLen * (0.35 + 0.65 * s.amount[tape]);
        double pos = 0.0;

        for (int k = 0; k < len && pos < limit; ++k)
        {
            for (int ch = 0; ch < 2; ++ch)
                dest.ch[ch][(size_t) k] += gain * Dsp::readCubic (src.ch[ch].data(), srcLen, pos);

            double rate = speed;
            if (tapeOn)
            {
                const double t = k / sr;
                if (s.tapeStart)
                    rate *= t < tapeTime ? 0.05 * std::pow (20.0, t / tapeTime) : 1.0;
                else if (t >= noteLen - tapeTime)
                    rate *= std::pow (0.04, (t - (noteLen - tapeTime)) / tapeTime);
            }

            pos += rate;
        }
    };

    for (const auto& hit : layout.hits)
    {
        if (shouldAbort && shouldAbort())
            return nullptr;

        const int index = hit.index;
        if (index < 0 || index >= (int) values.size() || s.mute[(size_t) juce::jmin (index, maxRepeats - 1)])
            continue;

        const auto& v = values[(size_t) index];
        const double level = buildGain (s, index, layout.count) * s.volume[(size_t) juce::jmin (index, maxRepeats - 1)];
        if (level <= 0.001)
            continue;

        const double start = firstHit + hit.time;
        // LENGTH above 100 % can reach past the word: end (with the release) at the clip end
        const double noteLen = juce::jmin (noteSeconds (s, hit.interval, syllableSeconds), layout.total - start);
        if (noteLen <= 0.0)
            continue;
        const int startSample = (int) std::round (start * sr);
        const int noteSamples = juce::jmax (1, (int) std::round (noteLen * sr));

        // --- pitch: TONE / ARP / OCTAVE --------------------------------------------------
        double pitch = 1.0, formant = 1.0, speed = 1.0;
        const double toneRatio = std::pow (2.0, v.tone / 12.0);
        const double arpRatio = std::pow (2.0, v.arpNote / 12.0);

        switch (s.toneMode)
        {
            case ToneMode::pitch:   pitch = toneRatio * arpRatio; break;
            case ToneMode::formant: pitch = arpRatio; formant = toneRatio; break;
            case ToneMode::both:    speed = toneRatio * arpRatio; break;
        }

        const bool tapeHere = s.on[tape] && (s.tapeScope == TapeScope::all
                                             || (s.tapeScope == TapeScope::first && index == 0)
                                             || (s.tapeScope == TapeScope::last && index == layout.count - 1));

        for (auto& c : note.ch)
            c.assign ((size_t) noteSamples, 0.0f);

        const bool onlyOctave = v.octaveMix > 0.0 && ! s.octaveDry;
        if (! onlyOctave)
            readVoice (voice (pitch, formant, speed, shouldAbort), speed, noteLen, tapeHere, 1.0f, note);

        if (v.octaveMix > 0.0)
        {
            const double octaveRatio = v.octave > 0.0 ? 2.0 : 0.5;
            const float gain = (float) (s.octaveDry ? v.octaveMix : 0.6 + 0.5 * v.octaveMix);

            if (s.toneMode == ToneMode::both)
                readVoice (voice (1.0, 1.0, speed * octaveRatio, shouldAbort), speed * octaveRatio, noteLen, tapeHere, gain, note);
            else
                readVoice (voice (pitch * octaveRatio, formant, 1.0, shouldAbort), 1.0, noteLen, tapeHere, gain, note);
        }

        // --- envelope: short fade in, hold, short fade out ---------------------------------
        {
            const double holdEnd = juce::jmax (0.004, noteLen - releaseSeconds);
            for (int k = 0; k < noteSamples; ++k)
            {
                const double t = k / sr;
                double g;
                if (t < attackSeconds)  g = t / attackSeconds;
                else if (t < holdEnd)   g = 1.0;
                else                    g = juce::jmax (0.0, (noteLen - t) / juce::jmax (1.0e-6, noteLen - holdEnd));

                for (auto& c : note.ch)
                    c[(size_t) k] *= (float) (g * level);
            }
        }

        // --- DIRT ---------------------------------------------------------------------------
        if (v.dirt > 0.01)
        {
            const double amount = std::round (20.0 * v.dirt) / 20.0;
            const float makeUp = (float) (1.0 - 0.45 * v.dirt);
            const double drive = 1.0 + 22.0 * amount;
            const double norm = 1.0 / std::tanh (drive);
            const double steps = std::pow (2.0, 6.0 - 4.0 * amount);
            const bool crush = s.dirtMode == DirtMode::crush;

            for (auto& c : note.ch)
                for (auto& x : c)
                {
                    const double in = juce::jlimit (-1.0, 1.0, (double) x);
                    x = (float) (crush ? std::round (in * steps) / steps : std::tanh (in * drive) * norm) * makeUp;
                }
        }

        // --- PHONE: band pass, mixed with the original ----------------------------------------
        if (v.phone > 0.01)
        {
            const double q = Dsp::webAudioQ (1.0);
            const double dry = 1.0 - v.phone, wet = 1.7 * v.phone;

            for (auto& c : note.ch)
            {
                Dsp::Biquad hp1, hp2, lp;
                hp1.set (Dsp::Biquad::Type::highpass, sr, s.phoneLowHz, q);
                hp2.set (Dsp::Biquad::Type::highpass, sr, s.phoneLowHz, q);
                lp.set (Dsp::Biquad::Type::lowpass, sr, s.phoneHighHz, q);

                for (auto& x : c)
                {
                    const double band = lp.process (hp2.process (hp1.process (x)));
                    x = (float) (dry * x + wet * band);
                }
            }
        }

        // --- PAN + WIDE send ----------------------------------------------------------------------
        const auto pan = Dsp::PanMatrix::forPan (v.pan);
        const float wideGain = (float) (0.9 * v.wide);
        const bool sendWide = ! wideSend.ch[0].empty() && v.wide > 0.01;

        for (int k = 0; k < noteSamples; ++k)
        {
            const int i = startSample + k;
            if (i < 0 || i >= total)
                continue;

            const float l = note.ch[0][(size_t) k], r = note.ch[1][(size_t) k];
            outL[i] += pan.left (l, r);
            outR[i] += pan.right (l, r);

            if (sendWide)
            {
                wideSend.ch[0][(size_t) i] += l * wideGain;
                wideSend.ch[1][(size_t) i] += r * wideGain;
            }
        }

        // --- SPACE send ---------------------------------------------------------------------------
        const bool feedsSpace = ! (riser && s.riserTarget == RiserTarget::toFirst && index > 0);

        if (! spaceSend.ch[0].empty() && v.space > 0.01 && feedsSpace)
        {
            const double sendStart = start - sendOffset;
            if (sendStart > -0.02)
            {
                Stereo send;
                for (auto& c : send.ch)
                    c.assign ((size_t) noteSamples, 0.0f);

                // Like the browser reference: the reverb gets the plain repeat (no TAPE, no
                // OCTAVE copy). An octave is the same note, so the riser still fits the repeats.
                readVoice (voice (pitch, formant, speed, shouldAbort), speed, noteLen, false, 1.0f, send);

                const float gain = (float) (v.space * level * (sendOffset > 0.0 ? 2.4 : 1.5) * 0.6);
                const int s0 = (int) std::round (juce::jmax (0.0, sendStart) * sr);
                const int fade = juce::jmin (noteSamples / 2, juce::jmax (1, (int) (sendFadeSeconds * sr)));

                for (int ch = 0; ch < 2; ++ch)
                    for (int k = 0; k < noteSamples && s0 + k < total; ++k)
                    {
                        float g = gain;
                        if (k < fade)                    g *= (float) k / (float) fade;
                        if (k >= noteSamples - fade)     g *= (float) (noteSamples - 1 - k) / (float) fade;
                        spaceSend.ch[ch][(size_t) (s0 + k)] += send.ch[ch][(size_t) k] * g;
                    }
            }
        }

        if (gateTail)
            gateSpans.push_back ({ start, start + hit.interval });
    }

    if (shouldAbort && shouldAbort())
        return nullptr;

    // --- WIDE bus ---------------------------------------------------------------------------------
    if (! wideSend.ch[0].empty())
        renderWide (wideSend, s.wideMode, sr, out->audio);

    // --- SPACE bus --------------------------------------------------------------------------------
    if (! spaceSend.ch[0].empty())
    {
        const bool huge = s.spaceSize == SpaceSize::huge;
        const double irSeconds = riser ? layout.lead : (huge ? 4.3 : 0.6);
        const double decay = huge ? 5.0 : 7.0;
        const auto key = juce::String (sr) + ":" + juce::String (irSeconds, 4) + ":" + juce::String (decay) + ":" + (riser ? "r" : "g");

        if (key != impulseKey)
        {
            impulse = makeSpaceImpulse (irSeconds, decay, riser, sr);
            impulseKey = key;
            convolvers[0] = {};
            convolvers[1] = {};
        }

        const double q = Dsp::webAudioQ (1.0);
        const double fadeLen = juce::jmin (0.3, juce::jmax (0.06, 0.12 * layout.total));
        const double fadeStart = layout.total - fadeLen;

        for (int ch = 0; ch < 2; ++ch)
        {
            if (! convolvers[ch].isPreparedFor (total))
            {
                juce::AudioBuffer<float> one (1, impulse.getNumSamples());
                one.copyFrom (0, 0, impulse, ch, 0, impulse.getNumSamples());
                convolvers[ch].prepare (one, total);
            }

            juce::AudioBuffer<float> wet;
            if (! convolvers[ch].process (spaceSend.ch[ch].data(), total, wet, shouldAbort))
                return nullptr;

            Dsp::Biquad hp, lp;
            hp.set (Dsp::Biquad::Type::highpass, sr, huge ? 510.0 : 370.0, q);
            lp.set (Dsp::Biquad::Type::lowpass, sr, huge ? 8000.0 : 3300.0, q);

            const float* w = wet.getReadPointer (0);
            float* dest = out->audio.getWritePointer (ch);
            size_t span = 0;

            for (int i = 0; i < total && i < wet.getNumSamples(); ++i)
            {
                double y = lp.process (hp.process (w[i]));
                const double t = i / sr;

                // GATE + HUGE: the reverb is cut at the end of every step
                if (gateTail && ! gateSpans.empty())
                {
                    while (span + 1 < gateSpans.size() && gateSpans[span + 1].start <= t)
                        ++span;

                    const auto& g = gateSpans[span];
                    if (t >= g.start)
                    {
                        const double holdEnd = juce::jmax (g.start, g.end - 0.02);
                        if (t >= g.end)          y = 0.0;
                        else if (t > holdEnd)    y *= (g.end - t) / juce::jmax (1.0e-6, g.end - holdEnd);
                    }
                }

                if (t > fadeStart)
                    y *= juce::jmax (0.0, (layout.total - t) / fadeLen);

                dest[i] += (float) y;
            }
        }
    }

    // --- the last 3 ms fade out, so WIDE echoes or long notes never stop with a click at the word --
    {
        const int fade = juce::jmin (total, juce::jmax (1, (int) std::round (0.003 * sr)));
        out->audio.applyGainRamp (total - fade, fade, 1.0f, 0.0f);
    }

    dropUnusedVoices();   // keep only what this sound needs
    scratch = {};

    // --- level: never louder than -1.4 dBFS ------------------------------------------------------
    const float peak = out->audio.getMagnitude (0, total);
    if (peak > outputCeiling)
        out->audio.applyGain ((float) (outputCeiling / peak));

    const int preset = matchFactoryPreset (s);
    out->fileDescription = (preset >= 0 ? juce::String (factoryPresets()[(size_t) preset].name) : juce::String ("Custom"))
                         + " " + juce::String (layout.count) + "x 1-" + juce::String (gridDenominators[juce::jlimit (0, numGrids - 1, s.grid)])
                         + (s.timing == Timing::dotted ? "D" : s.timing == Timing::triplet ? "T" : "");
    return out;
}

} // namespace choppa
