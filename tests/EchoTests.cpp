#include <vibe_core/vibe_core.h>
#include "EchoRenderer.h"

using namespace vibe;

namespace
{
    /** 0.1 s silence, 0.25 s vowel-like tone, 0.15 s silence (like the preVerse tests). */
    std::shared_ptr<Take> makeEchoTestTake (double sr)
    {
        const int total = (int) (0.5 * sr);
        juce::AudioBuffer<float> b (2, total);
        b.clear();
        juce::Random r (11);

        for (int i = (int) (0.1 * sr); i < (int) (0.35 * sr); ++i)
        {
            const double t = (i - 0.1 * sr) / sr;
            const double env = std::sin (juce::MathConstants<double>::pi * t / 0.25);
            const double v = env * (0.4 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * t)
                                  + 0.2 * std::sin (2.0 * juce::MathConstants<double>::pi * 660.0 * t)
                                  + 0.05 * (r.nextFloat() * 2.0f - 1.0f));
            b.setSample (0, i, (float) v);
            b.setSample (1, i, (float) v);
        }

        return Take::fromBuffer (b, total, sr);
    }

    /** RMS in dB of one channel (or both with channel = -1) between two times in seconds. */
    double rmsDb (const juce::AudioBuffer<float>& a, double sr, double from, double to, int channel = -1)
    {
        const int s = juce::jlimit (0, a.getNumSamples() - 1, (int) (from * sr));
        const int e = juce::jlimit (s + 1, a.getNumSamples(), (int) (to * sr));
        double sum = 0.0;
        int count = 0;

        for (int ch = 0; ch < a.getNumChannels(); ++ch)
        {
            if (channel >= 0 && ch != channel)
                continue;

            for (int i = s; i < e; ++i)
                sum += (double) a.getSample (ch, i) * a.getSample (ch, i);

            count += e - s;
        }

        return juce::Decibels::gainToDecibels (std::sqrt (sum / juce::jmax (1, count)), -200.0);
    }
}

struct EchoTest : juce::UnitTest
{
    EchoTest() : juce::UnitTest ("echo renderer", "echo") {}

    void runTest() override
    {
        const double sr = 48000.0;
        auto take = makeEchoTestTake (sr);

        RenderInput input;
        input.take = take;
        input.selection = SyllableDetector::defaultSelection (*take);
        input.bpm = 120.0;

        echo::Renderer renderer;

        beginTest ("knob, grid and length like the original");
        {
            expectEquals (echo::repeatsForPercent (0.0), 2);
            expectEquals (echo::repeatsForPercent (50.0), 8);
            expectEquals (echo::repeatsForPercent (100.0), 14);

            expectWithinAbsoluteError (echo::stepSeconds (120.0, 8, echo::Feel::straight), 0.25, 1.0e-9);
            expectWithinAbsoluteError (echo::stepSeconds (120.0, 8, echo::Feel::dotted), 0.375, 1.0e-9);
            expectWithinAbsoluteError (echo::stepSeconds (120.0, 8, echo::Feel::triplet), 0.25 * 2.0 / 3.0, 1.0e-9);
            expectWithinAbsoluteError (echo::stepSeconds (120.0, 64, echo::Feel::straight), 0.03125, 1.0e-9);

            echo::Params p;   // 8 repeats, 1/8
            expectWithinAbsoluteError (echo::clipSeconds (p, 120.0), 2.0, 1.0e-9);   // "8 repeats · 2.0 s"
        }

        beginTest ("classic: clip is repeats x step long, stereo, clean, below the ceiling");
        {
            echo::Params p;
            auto out = renderer.render (input, p);
            expect (out != nullptr);
            if (out == nullptr)
                return;

            expectEquals (out->audio.getNumSamples(), (int) std::round (2.0 * sr));
            expectEquals (out->audio.getNumChannels(), 2);
            expect (Shaping::isFinite (out->audio));
            expectLessThan (out->audio.getMagnitude (0, out->audio.getNumSamples()), juce::Decibels::decibelsToGain (-1.0f) + 1.0e-4f);
            expect (out->fileDescription.startsWith ("Classic 8x 1-8"));
        }

        beginTest ("echoes sit on the grid before the word, louder towards it");
        {
            echo::Params p;
            p.repeats = 6;
            p.gridDenominator = 4;   // 0.5 s steps, the 0.27 s syllable leaves gaps
            auto out = renderer.render (input, p);
            expect (out != nullptr);
            if (out == nullptr)
                return;

            const double step = 0.5, clip = 6 * step;
            expectWithinAbsoluteError (out->audio.getNumSamples() / sr, clip, 1.0e-6);

            double previous = -1000.0;
            for (int k = 6; k >= 1; --k)   // from the clip start (farthest) to the word
            {
                const double start = clip - k * step;
                const double echoDb = rmsDb (out->audio, sr, start + 0.03, start + 0.25);
                const double gapDb  = rmsDb (out->audio, sr, start + 0.32, start + 0.48);

                expectGreaterThan (echoDb - gapDb, 40.0, "echo " + juce::String (k) + " must stand out of the gap");
                expectGreaterThan (echoDb, previous + 2.0, "echo " + juce::String (k) + " must be louder than the one before");
                previous = echoDb;
            }

            // nothing in the last gap right before the word except silence
            expectLessThan (rmsDb (out->audio, sr, clip - 0.15, clip), previous - 40.0);

            // farthest vs. closest echo: the designed range
            const double first = rmsDb (out->audio, sr, 0.03, 0.25);
            expectWithinAbsoluteError (previous - first, echo::Renderer::rangeDb (6), 1.5);
        }

        beginTest ("every character, grid and feel renders with the right length");
        {
            for (auto c : { echo::Character::classic, echo::Character::phone, echo::Character::chorus })
                for (int grid : echo::gridDenominators)
                    for (auto feel : { echo::Feel::straight, echo::Feel::dotted, echo::Feel::triplet })
                        for (bool pingPong : { false, true })
                        {
                            echo::Params p;
                            p.character = c;
                            p.gridDenominator = grid;
                            p.feel = feel;
                            p.pingPong = pingPong;
                            p.repeats = 5;

                            auto o = renderer.render (input, p);
                            const int expected = (int) std::round (echo::clipSeconds (p, 120.0) * sr);
                            expect (o != nullptr && o->audio.getNumSamples() == expected && Shaping::isFinite (o->audio),
                                    echo::characterName (c) + " " + echo::gridName (grid, feel));
                        }
        }

        beginTest ("phone cuts the lows");
        {
            echo::Params p;
            auto classic = renderer.render (input, p);
            p.character = echo::Character::phone;
            auto phone = renderer.render (input, p);
            expect (classic != nullptr && phone != nullptr);

            if (classic != nullptr && phone != nullptr)
            {
                // share of the energy below ~250 Hz (the test tone has a 220 Hz part)
                auto lowShareDb = [sr] (const juce::AudioBuffer<float>& a)
                {
                    juce::AudioBuffer<float> low (a);
                    OfflineFilters::applyStatic (low, sr, OfflineFilters::Type::lowpass, 250.0, 0.7071, 2);
                    const double seconds = a.getNumSamples() / sr;
                    return rmsDb (low, sr, 0.0, seconds) - rmsDb (a, sr, 0.0, seconds);
                };

                expectLessThan (lowShareDb (phone->audio), lowShareDb (classic->audio) - 4.0);
            }
        }

        beginTest ("ping-pong: starts left, alternates, wide far away, closer at the word");
        {
            expectLessThan (echo::Renderer::pingPongPan (8, 8), 0.0);      // farthest (plays first): left
            expectGreaterThan (echo::Renderer::pingPongPan (7, 8), 0.0);   // then right
            expectGreaterThan (echo::Renderer::pingPongPan (1, 8), 0.0);   // 8 repeats: the last one is right
            expectLessThan (echo::Renderer::pingPongPan (1, 7), 0.0);      // 7 repeats: the last one is left
            expectGreaterThan (std::abs (echo::Renderer::pingPongPan (8, 8)), std::abs (echo::Renderer::pingPongPan (1, 8)) + 0.15);

            // the right channel comes slightly late, more so far away (measured in the reference)
            expectWithinAbsoluteError (echo::Renderer::pingPongRightDelaySeconds (1, 8), 0.00035, 1.0e-6);
            expectWithinAbsoluteError (echo::Renderer::pingPongRightDelaySeconds (8, 8), 0.0008, 1.0e-6);

            echo::Params p;
            p.repeats = 4;
            p.gridDenominator = 4;   // 0.5 s steps, no overlap
            p.pingPong = true;
            auto out = renderer.render (input, p);
            expect (out != nullptr);
            if (out == nullptr)
                return;

            const double clip = 2.0;
            for (int k = 1; k <= 4; ++k)
            {
                const double start = clip - k * 0.5;
                const double l = rmsDb (out->audio, sr, start + 0.03, start + 0.25, 0);
                const double r = rmsDb (out->audio, sr, start + 0.03, start + 0.25, 1);
                if ((4 - k) % 2 == 0) expectGreaterThan (l, r + 1.0, "echo " + juce::String (k) + " left");
                else                  expectGreaterThan (r, l + 1.0, "echo " + juce::String (k) + " right");
            }

            // the right copy of the farthest echo starts ~0.8 ms after the left one
            {
                const int s0 = juce::roundToInt ((clip - 4 * 0.5) * sr);
                const int w = (int) (0.05 * sr);
                const auto* L = out->audio.getReadPointer (0);
                const auto* R = out->audio.getReadPointer (1);
                int bestLag = 0;
                double best = -1.0;
                for (int lag = 0; lag <= 80; ++lag)
                {
                    double c = 0.0;
                    for (int i = 0; i < w; ++i)
                        c += (double) L[s0 + i] * R[s0 + i + lag];
                    if (c > best) { best = c; bestLag = lag; }
                }
                expectWithinAbsoluteError (bestLag / sr, 0.0008, 1.5 / sr);
            }

            const auto sideDb = [&] (int k)
            {
                const double start = clip - k * 0.5;
                return std::abs (rmsDb (out->audio, sr, start + 0.03, start + 0.25, 0)
                               - rmsDb (out->audio, sr, start + 0.03, start + 0.25, 1));
            };
            expectGreaterThan (sideDb (4), sideDb (1) + 4.0);   // farthest echo is clearly wider
        }

        beginTest ("curve: later swell makes the middle echoes quieter");
        {
            const double natural = echo::Renderer::echoGainDb (4, 8, 0.0);
            const double later   = echo::Renderer::echoGainDb (4, 8, 0.7);
            const double earlier = echo::Renderer::echoGainDb (4, 8, -0.7);
            expectLessThan (later, natural - 3.0);
            expectGreaterThan (earlier, natural + 3.0);

            // the end points stay where they are
            expectWithinAbsoluteError (echo::Renderer::echoGainDb (1, 8, 0.7), 0.0, 1.0e-6);
            expectWithinAbsoluteError (echo::Renderer::echoGainDb (8, 8, 0.7), -echo::Renderer::rangeDb (8), 1.0e-6);
        }

        beginTest ("tempo changes the length, absurd tempos stay bounded");
        {
            echo::Params p;
            RenderInput slow = input;
            slow.bpm = 90.0;
            auto o = renderer.render (slow, p);
            expect (o != nullptr);
            if (o != nullptr)
                expectWithinAbsoluteError (o->audio.getNumSamples() / sr, 8 * 60.0 / 90.0 / 2.0, 1.0e-4);

            p.repeats = 14;
            p.gridDenominator = 2;
            p.feel = echo::Feel::dotted;
            slow.bpm = 10.0;
            expectLessThan (echo::clipSeconds (p, slow.bpm), echo::Renderer::maxClipSeconds + 1.0e-6);
        }

        beginTest ("same input = same output (stable re-renders)");
        {
            echo::Params p;
            p.character = echo::Character::chorus;
            p.pingPong = true;
            auto a = renderer.render (input, p);
            auto b = renderer.render (input, p);
            expect (a != nullptr && b != nullptr);

            if (a != nullptr && b != nullptr)
            {
                float maxDiff = 0.0f;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < a->audio.getNumSamples(); ++i)
                        maxDiff = juce::jmax (maxDiff, std::abs (a->audio.getSample (ch, i) - b->audio.getSample (ch, i)));
                expectLessThan (maxDiff, 1.0e-6f);
            }
        }

        beginTest ("session: renders in the background");
        {
            echo::Renderer sessionRenderer;
            ClipSession session ("echoTest", [&] (const RenderInput& in, const ClipSession::AbortCheck& abort)
            {
                return sessionRenderer.render (in, echo::Params{}, abort);
            });

            session.setTake (take);
            juce::Thread::sleep (30);
            expect (session.waitForRender (10000));
            expect (session.getResult() != nullptr);
        }
    }
};

static EchoTest echoTest;
