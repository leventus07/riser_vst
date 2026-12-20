#include <vibe_core/vibe_core.h>
#include "PreVerseRenderer.h"

using namespace vibe;

namespace
{
    std::shared_ptr<Take> makeSyllableTake (double sr)
    {
        // 0.1 s silence, 0.25 s vowel-like tone with envelope, 0.15 s silence
        const int total = (int) (0.5 * sr);
        juce::AudioBuffer<float> b (2, total);
        b.clear();
        juce::Random r (7);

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

    double sectionRmsDb (const juce::AudioBuffer<float>& a, double from, double to)
    {
        const int s = (int) (from * a.getNumSamples());
        const int e = juce::jmax (s + 1, (int) (to * a.getNumSamples()));
        double sum = 0.0;
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            for (int i = s; i < e; ++i)
                sum += (double) a.getSample (ch, i) * a.getSample (ch, i);
        return juce::Decibels::gainToDecibels (std::sqrt (sum / ((e - s) * a.getNumChannels())), -200.0);
    }
}

struct PreVerseTest : juce::UnitTest
{
    PreVerseTest() : juce::UnitTest ("preVerse renderer", "preverse") {}

    void runTest() override
    {
        const double sr = 48000.0;
        auto take = makeSyllableTake (sr);

        RenderInput input;
        input.take = take;
        input.selection = SyllableDetector::defaultSelection (*take);
        input.bpm = 120.0;

        beginTest ("knob mapping 0.5 .. 5 s");
        expectWithinAbsoluteError (preverse::lengthSecondsForPercent (0.0), 0.5, 1.0e-9);
        expectWithinAbsoluteError (preverse::lengthSecondsForPercent (100.0), 5.0, 1.0e-9);
        expectWithinAbsoluteError (preverse::lengthSecondsForPercent (50.0), 2.33, 0.01);

        beginTest ("classic: swells towards the end, ends on the word");
        preverse::Renderer renderer;
        preverse::Params p;
        auto out = renderer.render (input, p);
        expect (out != nullptr);
        if (out == nullptr)
            return;

        const auto range = input.selection.toSamples (take->getNumSamples());
        const int expected = range.getLength() + (int) std::round (preverse::lengthSecondsForPercent (50.0) * sr) - 1;
        expectEquals (out->audio.getNumSamples(), expected);
        expectEquals (out->audio.getNumChannels(), 2);
        expect (Shaping::isFinite (out->audio));
        expectGreaterThan (sectionRmsDb (out->audio, 0.88, 0.98) - sectionRmsDb (out->audio, 0.05, 0.15), 25.0);
        expectLessThan (out->audio.getMagnitude (0, out->audio.getNumSamples()), juce::Decibels::decibelsToGain (-1.0f) + 1.0e-4f);
        expect (out->fileDescription.startsWith ("Classic 2.3s"));

        beginTest ("every character and tremolo rate renders");
        for (auto c : { preverse::Character::classic, preverse::Character::phone, preverse::Character::chorus })
            for (int rate : { 0, 8, 16, 32, 64 })
            {
                preverse::Params q;
                q.character = c;
                q.tremolo = rate != 0;
                q.tremoloDenominator = rate != 0 ? rate : 8;
                auto o = renderer.render (input, q);
                expect (o != nullptr && o->audio.getNumSamples() > 0 && Shaping::isFinite (o->audio));
            }

        beginTest ("longer knob = longer clip");
        preverse::Params shortP, longP;
        shortP.lengthPercent = 0.0;
        longP.lengthPercent = 100.0;
        auto shortOut = renderer.render (input, shortP);
        auto longOut = renderer.render (input, longP);
        expect (shortOut != nullptr && longOut != nullptr);
        if (shortOut != nullptr && longOut != nullptr)
        {
            expectWithinAbsoluteError (shortOut->audio.getNumSamples() / sr, 0.5 + range.getLength() / sr, 0.01);
            expectWithinAbsoluteError (longOut->audio.getNumSamples() / sr, 5.0 + range.getLength() / sr, 0.01);
        }

        beginTest ("curve: later swell makes the middle quieter");
        preverse::Params late, natural;
        late.curve = 1.0;
        auto lateOut = renderer.render (input, late);
        auto naturalOut = renderer.render (input, natural);
        if (lateOut != nullptr && naturalOut != nullptr)
        {
            const double lateDiff = sectionRmsDb (lateOut->audio, 0.45, 0.55) - sectionRmsDb (lateOut->audio, 0.95, 0.99);
            const double natDiff  = sectionRmsDb (naturalOut->audio, 0.45, 0.55) - sectionRmsDb (naturalOut->audio, 0.95, 0.99);
            expectLessThan (lateDiff, natDiff - 4.0);
        }

        beginTest ("same input = same output (stable re-renders)");
        preverse::Renderer second;
        auto again = second.render (input, natural);
        if (again != nullptr && naturalOut != nullptr)
        {
            float maxDiff = 0.0f;
            for (int i = 0; i < again->audio.getNumSamples(); ++i)
                maxDiff = juce::jmax (maxDiff, std::abs (again->audio.getSample (0, i) - naturalOut->audio.getSample (0, i)));
            expectLessThan (maxDiff, 1.0e-6f);
        }

        beginTest ("session: renders in the background and restores its state");
        {
            preverse::Renderer sessionRenderer;
            ClipSession session ("preVerseTest", [&] (const RenderInput& in, const ClipSession::AbortCheck& abort)
            {
                return sessionRenderer.render (in, preverse::Params{}, abort);
            });

            session.setTake (take);
            juce::Thread::sleep (30);
            expect (session.waitForRender (10000));
            expect (session.getResult() != nullptr);

            juce::ValueTree state ("Session");
            session.writeState (state);

            preverse::Renderer otherRenderer;
            ClipSession other ("preVerseTest", [&] (const RenderInput& in, const ClipSession::AbortCheck& abort)
            {
                return otherRenderer.render (in, preverse::Params{}, abort);
            });

            other.readState (state);
            expect (other.getTake() != nullptr);
            if (other.getTake() != nullptr)
                expectEquals (other.getTake()->getNumSamples(), take->getNumSamples());
            expectWithinAbsoluteError (other.getSelection().start, session.getSelection().start, 1.0e-9);
            expectWithinAbsoluteError (other.getSelection().end, session.getSelection().end, 1.0e-9);
        }
    }
};

static PreVerseTest preVerseTest;
