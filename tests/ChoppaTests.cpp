#include <vibe_core/vibe_core.h>
#include "ChoppaRenderer.h"
#include "ChoppaDsp.h"
#include "ChoppaParameters.h"

using namespace vibe;

namespace
{
    /** 0.1 s silence, a 0.25 s "vowel" (harmonics of f0 with an envelope), 0.15 s silence. */
    std::shared_ptr<Take> makeVowelTake (double sr, double f0 = 220.0, double seconds = 0.25)
    {
        const int total = (int) ((0.25 + seconds) * sr);
        juce::AudioBuffer<float> b (2, total);
        b.clear();

        for (int i = (int) (0.1 * sr); i < (int) ((0.1 + seconds) * sr); ++i)
        {
            const double t = (i - 0.1 * sr) / sr;
            const double env = std::sin (juce::MathConstants<double>::pi * t / seconds);
            double v = 0.0;
            for (int h = 1; h <= 8; ++h)   // simple formant-ish spectrum, strongest around 700 Hz
                v += std::sin (juce::MathConstants<double>::twoPi * f0 * h * t) / (1.0 + std::abs (f0 * h - 700.0) / 300.0);
            b.setSample (0, i, (float) (0.3 * env * v));
            b.setSample (1, i, (float) (0.3 * env * v));
        }

        return Take::fromBuffer (b, total, sr);
    }

    std::vector<float> harmonicTone (double sr, double f0, double seconds)
    {
        std::vector<float> x ((size_t) (sr * seconds));
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / sr;
            double v = 0.0;
            for (int h = 1; h <= 10; ++h)
                v += std::sin (juce::MathConstants<double>::twoPi * f0 * h * t) / (1.0 + std::abs (f0 * h - 900.0) / 250.0);
            x[i] = (float) (0.25 * v);
        }
        return x;
    }

    double rmsDb (const juce::AudioBuffer<float>& a, int from, int to)
    {
        from = juce::jlimit (0, a.getNumSamples(), from);
        to = juce::jlimit (from, a.getNumSamples(), to);
        double sum = 0.0;
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            for (int i = from; i < to; ++i)
                sum += (double) a.getSample (ch, i) * a.getSample (ch, i);
        return juce::Decibels::gainToDecibels (std::sqrt (sum / juce::jmax (1, (to - from) * a.getNumChannels())), -200.0);
    }
}

struct ChoppaLayoutTest : juce::UnitTest
{
    ChoppaLayoutTest() : juce::UnitTest ("choppa layout and patterns", "choppa") {}

    void runTest() override
    {
        using namespace choppa;

        beginTest ("random generator is the same as in the reference");
        {
            SeededRandom r (1);
            expectWithinAbsoluteError (r.next(), 0.546456075739, 1.0e-9);
            expectWithinAbsoluteError (r.next(), 0.459556290414, 1.0e-9);
            SeededRandom r2 (998);
            expectWithinAbsoluteError (r2.next(), 0.638431727653, 1.0e-9);
        }

        beginTest ("steps, maximum repeats and clip length");
        {
            Settings s;
            expectWithinAbsoluteError (stepSeconds (s, 120.0), 0.25, 1.0e-9);           // 1/8 at 120
            s.timing = Timing::dotted;
            expectWithinAbsoluteError (stepSeconds (s, 120.0), 0.375, 1.0e-9);
            s.timing = Timing::triplet;
            expectWithinAbsoluteError (stepSeconds (s, 120.0), 0.25 * 2.0 / 3.0, 1.0e-9);
            s.timing = Timing::straight;

            s.grid = 0; s.repeats = 40;
            expectEquals (repeatCount (s), 8);
            s.grid = 3;
            expectEquals (repeatCount (s), 40);

            // Default preset: 2 x 1/8 + a 2 bar riser = 4.5 s = 2.25 bars
            Settings d;
            applyFactoryPreset (d, 0);
            const auto l = makeLayout (d, 120.0, 0.19);
            expectWithinAbsoluteError (l.total, 4.5, 1.0e-9);
            expectWithinAbsoluteError (l.lead, 4.0, 1.0e-9);
            expectEquals (clipLengthLabel (l), juce::String ("2.25 BARS"));

            // FIT BEAT: 3 x 1/16 = 0.375 s -> 0.5 s (one beat), silence in front
            Settings f;
            f.grid = 3; f.repeats = 3;
            auto fit = makeLayout (f, 120.0, 0.2);
            expectWithinAbsoluteError (fit.total, 0.5, 1.0e-9);
            expectWithinAbsoluteError (fit.pad, 0.125, 1.0e-9);
            f.fitBeat = false;
            expectWithinAbsoluteError (makeLayout (f, 120.0, 0.2).total, 0.375, 1.0e-9);

            // FULL: one whole syllable
            f.full = true;
            auto full = makeLayout (f, 120.0, 0.3);
            expectEquals ((int) full.hits.size(), 1);
            expectWithinAbsoluteError (full.stutter, 0.3, 1.0e-9);
        }

        beginTest ("RUSH: faster, slower, scatter");
        {
            Settings s;
            s.repeats = 8; s.grid = 3;
            s.on[rush] = true;
            s.rushMode = RushMode::faster;
            auto l = makeLayout (s, 120.0, 0.2);
            expectEquals ((int) l.hits.size(), 8);
            expectGreaterThan (l.hits.front().interval, l.hits.back().interval);
            expectWithinAbsoluteError (l.hits.back().time + l.hits.back().interval, 8 * 0.125, 1.0e-9);

            s.rushMode = RushMode::slower;
            l = makeLayout (s, 120.0, 0.2);
            expectLessThan (l.hits.front().interval, l.hits.back().interval);

            s.rushMode = RushMode::scatter;
            s.amount[rush] = 1.0;
            s.repeats = 16;
            l = makeLayout (s, 120.0, 0.2);
            expectEquals (l.hits.front().index, 0);
            expectEquals (l.hits.back().index, 15);
            expect (l.hits.size() != 16);
        }

        beginTest ("per repeat values: tone glide, arp, pan, ramps");
        {
            Settings s;
            s.tone = 6.0;
            auto v = makeRepeatValues (s, 4);
            expectWithinAbsoluteError (v[0].tone, 6.0, 1.0e-9);
            expectWithinAbsoluteError (v[3].tone, 0.0, 1.0e-9);

            s.on[arp] = true;
            s.arpNotes = 4; s.arpChord = ArpChord::major; s.arpDir = ArpDir::up;
            v = makeRepeatValues (s, 5);
            expectEquals ((int) v[1].arpNote, 4);
            expectEquals ((int) v[3].arpNote, 12);
            expectEquals ((int) v[4].arpNote, 0);
            expectWithinAbsoluteError (v[0].tone, 0.0, 1.0e-9);   // SET BY ARP
            s.arpDir = ArpDir::down;
            v = makeRepeatValues (s, 2);
            expectEquals ((int) v[0].arpNote, 12);

            s.on[pan] = true;
            s.panPattern = PanPattern::pingPong;
            s.amount[pan] = 1.0;
            v = makeRepeatValues (s, 8);
            expectLessThan (v[0].pan, 0.0);
            expectGreaterThan (v[1].pan, 0.0);
            expectLessThan (std::abs (v[7].pan), std::abs (v[1].pan));   // narrower towards the word

            expectWithinAbsoluteError (rampValue (1.0, Ramp::growing, 0, 5), 0.12, 1.0e-9);
            expectWithinAbsoluteError (rampValue (1.0, Ramp::fading, 4, 5), 0.12, 1.0e-9);
            expectWithinAbsoluteError (rampValue (1.0, Ramp::lastOnly, 3, 5), 0.0, 1.0e-9);
            expectWithinAbsoluteError (rampValue (1.0, Ramp::lastOnly, 4, 5), 1.0, 1.0e-9);
        }

        beginTest ("LENGTH: gaps, one step, overlap, whole");
        {
            Settings s;   // 1/8 at 120 = 0.25 s step
            s.length = 0.5;
            expectEquals (lengthLabel (s, 120.0, 0.4), juce::String ("GAPS"));
            s.length = 1.0;
            expectEquals (lengthLabel (s, 120.0, 0.4), juce::String ("ONE STEP"));
            s.length = 1.5;
            expectEquals (lengthLabel (s, 120.0, 0.4), juce::String ("OVERLAP"));
            s.length = 2.0;
            expectEquals (lengthLabel (s, 120.0, 0.4), juce::String ("WHOLE"));
            s.length = 1.0;
            expectEquals (lengthLabel (s, 120.0, 0.1), juce::String ("WHOLE"));   // short syllable fits whole
            expectWithinAbsoluteError (noteSeconds (s, 0.25, 0.4), 0.25, 1.0e-9);
        }

        beginTest ("presets: 9, recognised, Custom after a change, dice keeps the timing");
        {
            expectEquals ((int) factoryPresets().size(), 9);

            for (int i = 0; i < 9; ++i)
            {
                Settings s;
                applyFactoryPreset (s, i);
                expectEquals (matchFactoryPreset (s), i);
            }

            Settings s;
            applyFactoryPreset (s, 3);
            s.amount[dirt] += 0.2;
            expectEquals (matchFactoryPreset (s), -1);

            juce::Random r (5);
            Settings d;
            d.repeats = 9; d.grid = 4; d.build = -0.3; d.length = 0.5;
            randomise (d, r);
            expectEquals (d.repeats, 9);
            expectEquals (d.grid, 4);
            expectWithinAbsoluteError (d.build, -0.3, 1.0e-9);
            expectWithinAbsoluteError (d.length, 0.5, 1.0e-9);

            // the dice never deals a riser into the first repeat that gets no reverb
            for (int seed = 0; seed < 400; ++seed)
            {
                juce::Random rr (seed);
                Settings x;
                randomise (x, rr);
                expect (! (x.spaceMode == SpaceMode::riser && x.riserTarget == RiserTarget::toFirst
                           && x.spaceRamp == Ramp::lastOnly));
            }
        }
    }
};

struct ChoppaPitchTest : juce::UnitTest
{
    ChoppaPitchTest() : juce::UnitTest ("choppa pitch shifter", "choppa") {}

    void runTest() override
    {
        const double sr = 48000.0;
        const auto tone = harmonicTone (sr, 220.0, 0.4);

        beginTest ("pitch detection");
        expectWithinAbsoluteError (choppa::PitchShifter::detectPitch (tone.data(), (int) tone.size(), sr), 220.0, 0.01 * (220.0));

        choppa::PitchShifter shifter;
        shifter.analyse (tone, sr);
        expect (shifter.isAnalysed());
        expectGreaterThan ((int) shifter.getMarks().size(), 70);

        auto pitchOf = [&] (const std::vector<float>& x)
        {
            // measure in the middle, away from the edges
            const int from = (int) (x.size() / 4);
            return choppa::PitchShifter::detectPitch (x.data() + from, (int) x.size() / 2, sr);
        };

        beginTest ("PITCH: +7 and -12 semitones, same length");
        {
            const auto up = shifter.process (tone, std::pow (2.0, 7.0 / 12.0), 1.0);
            expectEquals ((int) up.size(), (int) tone.size());
            expectWithinAbsoluteError (pitchOf (up), 220.0 * std::pow (2.0, 7.0 / 12.0), 0.03 * 220.0 * std::pow (2.0, 7.0 / 12.0));

            const auto down = shifter.process (tone, 0.5, 1.0);
            expectWithinAbsoluteError (pitchOf (down), 110.0, 0.03 * (110.0));
        }

        beginTest ("FORMANT: colour changes, pitch stays");
        {
            const auto angel = shifter.process (tone, 1.0, std::pow (2.0, 5.0 / 12.0));
            expectEquals ((int) angel.size(), (int) tone.size());
            expectWithinAbsoluteError (pitchOf (angel), 220.0, 0.03 * (220.0));

            // brighter: more energy above 1.5 kHz than the original
            auto highEnergy = [&] (const std::vector<float>& x)
            {
                std::vector<float> y (x);
                choppa::Dsp::Biquad hp;
                hp.set (choppa::Dsp::Biquad::Type::highpass, sr, 1500.0, 0.7071);
                hp.process (y.data(), (int) y.size());
                double e = 0.0, all = 0.0;
                for (size_t i = y.size() / 4; i < y.size() * 3 / 4; ++i) { e += (double) y[i] * y[i]; all += (double) x[i] * x[i]; }
                return e / juce::jmax (1.0e-12, all);
            };
            expectGreaterThan (highEnergy (angel), highEnergy (tone) * 1.3);

            const auto demon = shifter.process (tone, 1.0, std::pow (2.0, -5.0 / 12.0));
            expectWithinAbsoluteError (pitchOf (demon), 220.0, 0.03 * (220.0));
            expectLessThan (highEnergy (demon), highEnergy (tone));
        }
    }
};

struct ChoppaRendererTest : juce::UnitTest
{
    ChoppaRendererTest() : juce::UnitTest ("choppa renderer", "choppa") {}

    void runTest() override
    {
        using namespace choppa;
        const double sr = 48000.0;
        auto take = makeVowelTake (sr);

        RenderInput input;
        input.take = take;
        input.selection = SyllableDetector::defaultSelection (*take);
        input.bpm = 120.0;
        const auto range = Renderer::syllableRange (*take, input.selection);

        beginTest ("every factory preset renders, at the right length, never above -1.4 dBFS");
        Renderer renderer;
        for (int i = 0; i < (int) factoryPresets().size(); ++i)
        {
            Settings s;
            applyFactoryPreset (s, i);
            auto out = renderer.render (input, s);
            expect (out != nullptr);
            if (out == nullptr)
                continue;

            const auto layout = makeLayout (s, 120.0, range.getLength() / sr);
            expectEquals (out->audio.getNumSamples(), (int) std::ceil (layout.total * sr));
            expect (Shaping::isFinite (out->audio));
            const float peak = out->audio.getMagnitude (0, out->audio.getNumSamples());
            expectGreaterThan (peak, 0.01f);
            expectLessOrEqual (peak, 0.8501f);
            expect (out->fileDescription.startsWith (factoryPresets()[(size_t) i].name));
        }

        beginTest ("the repeats sit on the grid and the clip ends on the word");
        {
            Settings s;
            s.repeats = 4; s.grid = 2;   // 4 x 1/8 = 1 s, no modules
            auto out = renderer.render (input, s);
            expect (out != nullptr);
            if (out != nullptr)
            {
                expectEquals (out->audio.getNumSamples(), (int) (1.0 * sr));
                for (int k = 0; k < 4; ++k)
                {
                    const int hit = (int) (k * 0.25 * sr);
                    expectGreaterThan (rmsDb (out->audio, hit + (int) (0.02 * sr), hit + (int) (0.1 * sr)), -40.0);
                }
                // LENGTH 86 % of 0.25 s: the end of every step is silent
                expectLessThan (rmsDb (out->audio, (int) (0.225 * sr), (int) (0.245 * sr)), -80.0);
            }
        }

        beginTest ("mute and volume bars");
        {
            Settings s;
            s.repeats = 4; s.grid = 2; s.build = 0.0;
            s.mute[1] = true;
            s.volume[2] = 0.25f;
            auto out = renderer.render (input, s);
            if (out != nullptr)
            {
                expectLessThan (rmsDb (out->audio, (int) (0.25 * sr), (int) (0.5 * sr)), -100.0);
                const double third = rmsDb (out->audio, (int) (0.5 * sr), (int) (0.7 * sr));
                const double first = rmsDb (out->audio, 0, (int) (0.2 * sr));
                expectWithinAbsoluteError (first - third, 12.0, 1.0);
            }
        }

        beginTest ("BUILD: louder towards the word");
        {
            Settings s;
            s.repeats = 4; s.grid = 2; s.build = 1.0;
            auto out = renderer.render (input, s);
            if (out != nullptr)
                expectGreaterThan (rmsDb (out->audio, (int) (0.75 * sr), (int) (0.95 * sr)) - rmsDb (out->audio, 0, (int) (0.2 * sr)), 12.0);
        }

        beginTest ("all modules and tone modes together stay finite");
        for (auto mode : { ToneMode::pitch, ToneMode::formant, ToneMode::both })
            for (int wideMode = 0; wideMode < 4; ++wideMode)
            {
                Settings s;
                s.repeats = 6; s.grid = 3;
                s.toneMode = mode;
                s.tone = -5.0;
                s.on.fill (true);
                s.wideMode = (WideMode) wideMode;
                s.spaceMode = wideMode % 2 == 0 ? SpaceMode::riser : SpaceMode::gate;
                s.rushMode = (RushMode) (wideMode % 3);
                auto out = renderer.render (input, s);
                expect (out != nullptr && Shaping::isFinite (out->audio) && out->audio.getMagnitude (0, out->audio.getNumSamples()) > 0.01f);
            }

        beginTest ("same input = same output");
        {
            Settings s;
            applyFactoryPreset (s, 4);   // random panning
            Renderer a, b;
            auto x = a.render (input, s);
            auto y = b.render (input, s);
            expect (x != nullptr && y != nullptr);
            if (x != nullptr && y != nullptr)
            {
                float maxDiff = 0.0f;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < x->audio.getNumSamples(); ++i)
                        maxDiff = juce::jmax (maxDiff, std::abs (x->audio.getSample (ch, i) - y->audio.getSample (ch, i)));
                expectLessThan (maxDiff, 1.0e-6f);
            }
        }

        auto maxDifference = [] (const RenderOutput& x, const RenderOutput& y)
        {
            float d = x.audio.getNumSamples() == y.audio.getNumSamples() ? 0.0f : 1.0f;
            for (int ch = 0; ch < 2 && d < 1.0f; ++ch)
                for (int i = 0; i < x.audio.getNumSamples(); ++i)
                    d = juce::jmax (d, std::abs (x.audio.getSample (ch, i) - y.audio.getSample (ch, i)));
            return d;
        };

        beginTest ("a render stopped during the pitch analysis leaves nothing wrong behind");
        {
            Settings s;
            s.tone = -12.0;
            s.toneMode = ToneMode::pitch;
            s.repeats = 4;

            Renderer stopped, fresh;
            int calls = 0;
            auto stopSoon = [&calls] { return ++calls > 1; };   // stops inside the analysis
            expect (stopped.render (input, s, stopSoon) == nullptr);

            auto again = stopped.render (input, s);
            auto reference = fresh.render (input, s);
            expect (again != nullptr && reference != nullptr);
            if (again != nullptr && reference != nullptr)
                expectLessThan (maxDifference (*again, *reference), 1.0e-6f);
        }

        beginTest ("sweeping TONE keeps the results identical to a fresh renderer");
        {
            Settings s;
            s.toneMode = ToneMode::pitch;
            s.repeats = 8;
            s.on[octave] = true;
            Renderer sweeping;

            for (double t = -12.0; t <= 12.0; t += 1.5)
            {
                s.tone = t;
                expect (sweeping.render (input, s) != nullptr);
            }

            s.tone = 5.0;
            Renderer fresh;
            auto a = sweeping.render (input, s);
            auto b = fresh.render (input, s);
            expect (a != nullptr && b != nullptr);
            if (a != nullptr && b != nullptr)
                expectLessThan (maxDifference (*a, *b), 1.0e-6f);
        }

        beginTest ("the SPACE riser is equally loud at 44.1, 48 and 96 kHz");
        {
            auto riserLevel = [] (double rate)
            {
                auto t = makeVowelTake (rate);
                RenderInput in;
                in.take = t;
                in.selection = SyllableDetector::defaultSelection (*t);
                in.bpm = 120.0;

                Settings s;
                applyFactoryPreset (s, 4);   // Wide Scatter: SPACE 70 %, HUGE riser into the word
                Renderer r;
                auto out = r.render (in, s);
                if (out == nullptr)
                    return -200.0;

                const auto layout = makeLayout (s, 120.0, Renderer::syllableRange (*t, in.selection).getLength() / rate);
                const int firstHit = (int) (layout.firstHitTime() * rate);
                return rmsDb (out->audio, firstHit - (int) (1.0 * rate), firstHit - (int) (0.02 * rate));
            };

            const double at48 = riserLevel (48000.0);
            expectGreaterThan (at48, -80.0);
            expectWithinAbsoluteError (riserLevel (44100.0), at48, 1.0);
            expectWithinAbsoluteError (riserLevel (96000.0), at48, 1.0);
        }

        beginTest ("the clip ends in silence (no click at the word)");
        for (int preset : { 3, 4, 5 })   // WIDE on
            for (double length : { 0.86, 1.6, 2.0 })
            {
                Settings s;
                applyFactoryPreset (s, preset);
                s.length = length;
                auto out = renderer.render (input, s);
                expect (out != nullptr);
                if (out == nullptr)
                    continue;

                const int n = out->audio.getNumSamples();
                expectLessThan (out->audio.getMagnitude (n - 2, 2), 1.0e-3f);
            }
    }
};

class ChoppaParameterTest : public juce::UnitTest
{
public:
    ChoppaParameterTest() : juce::UnitTest ("choppa parameters", "choppa") {}

    void runTest() override
    {
        using namespace choppa;
        const auto& specs = Parameters::all();

        beginTest ("ids are unique and can be found");
        {
            juce::StringArray ids;
            for (const auto& spec : specs)
            {
                expect (! ids.contains (spec.id), juce::String ("duplicate id ") + spec.id);
                ids.add (spec.id);
                expect (Parameters::find (spec.id) == &spec);
            }

            for (int m = 0; m < numModules; ++m)
            {
                expect (Parameters::find (Parameters::moduleIds (m).on) != nullptr);
                expect (Parameters::find (Parameters::moduleIds (m).amount) != nullptr);
            }
        }

        beginTest ("the defaults are the factory preset Default");
        {
            Settings s;
            for (const auto& spec : specs)
                spec.set (s, spec.defaultValue);

            expectEquals (matchFactoryPreset (s), 0);
            expect (s.fitBeat && s.toneMode == ToneMode::formant);
        }

        beginTest ("preset files keep every value");
        {
            juce::Random r (7);

            for (int k = 0; k < 25; ++k)
            {
                Settings a;
                randomise (a, r);
                a.repeats = 1 + r.nextInt (64);
                a.grid = r.nextInt (numGrids);
                a.timing = (Timing) r.nextInt (3);
                a.tone = 0.5 * (r.nextInt (49) - 24);
                a.build = (r.nextInt (201) - 100) / 100.0;
                a.length = (5 + r.nextInt (196)) / 100.0;
                a.toneMode = (ToneMode) r.nextInt (3);

                const auto tree = Parameters::toTree (a, "ChoppaPreset");
                Settings b;
                Parameters::fromTree (tree, b);

                for (const auto& spec : specs)
                    expectWithinAbsoluteError (spec.get (b), spec.get (a), 1.0e-3f, spec.id);
            }
        }

        beginTest ("values stay inside the parameter ranges");
        {
            juce::Random r (11);

            for (int k = 0; k < 50; ++k)
            {
                Settings s;
                randomise (s, r);

                for (const auto& spec : specs)
                {
                    const float v = spec.get (s);
                    expect (v >= spec.minimum - 1.0e-4f && v <= spec.maximum + 1.0e-4f, spec.id);
                }
            }
        }
    }
};

static ChoppaParameterTest choppaParameterTest;
static ChoppaLayoutTest choppaLayoutTest;
static ChoppaPitchTest choppaPitchTest;
static ChoppaRendererTest choppaRendererTest;
