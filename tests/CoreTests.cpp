#include <vibe_core/vibe_core.h>

using namespace vibe;

namespace
{
    double rms (const float* d, int n)
    {
        double s = 0.0;
        for (int i = 0; i < n; ++i) s += (double) d[i] * d[i];
        return n > 0 ? std::sqrt (s / n) : 0.0;
    }

    juce::AudioBuffer<float> noiseBurst (double sr, std::initializer_list<std::pair<double, double>> bursts, double total)
    {
        juce::AudioBuffer<float> b (2, (int) (total * sr));
        b.clear();
        juce::Random r (42);
        for (auto [start, len] : bursts)
            for (int i = (int) (start * sr); i < (int) ((start + len) * sr) && i < b.getNumSamples(); ++i)
            {
                const float v = (r.nextFloat() * 2.0f - 1.0f) * 0.5f;
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
        return b;
    }
}

//==============================================================================
struct ConvolverTest : juce::UnitTest
{
    ConvolverTest() : juce::UnitTest ("OfflineConvolver", "vibe") {}

    void runTest() override
    {
        beginTest ("FFT convolution equals direct convolution");
        juce::Random r (1);
        std::vector<float> x (1000);
        for (auto& v : x) v = r.nextFloat() * 2.0f - 1.0f;

        juce::AudioBuffer<float> h (2, 300);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 300; ++i)
                h.setSample (ch, i, (r.nextFloat() * 2.0f - 1.0f) * std::exp (-i / 60.0f));

        OfflineConvolver conv;
        conv.prepare (h, (int) x.size());
        juce::AudioBuffer<float> out;
        expect (conv.process (x.data(), (int) x.size(), out));
        expectEquals (out.getNumSamples(), 1000 + 300 - 1);

        for (int ch = 0; ch < 2; ++ch)
        {
            std::vector<float> ref (1299);
            OfflineConvolver::convolveDirect (x.data(), 1000, h.getReadPointer (ch), 300, ref.data());
            float maxErr = 0.0f;
            for (int i = 0; i < 1299; ++i)
                maxErr = juce::jmax (maxErr, std::abs (ref[(size_t) i] - out.getSample (ch, i)));
            expectLessThan (maxErr, 1.0e-3f);
        }

        beginTest ("abort stops the convolution");
        expect (! conv.process (x.data(), (int) x.size(), out, [] { return true; }));
    }
};

static ConvolverTest convolverTest;

//==============================================================================
struct ImpulseTest : juce::UnitTest
{
    ImpulseTest() : juce::UnitTest ("ReverbImpulse", "vibe") {}

    void runTest() override
    {
        const double sr = 48000.0;
        ReverbImpulse::Settings s;
        s.lengthSeconds = 2.0;
        auto ir = ReverbImpulse::make (s, sr);

        beginTest ("length and stereo");
        expectEquals (ir.getNumChannels(), 2);
        expectEquals (ir.getNumSamples(), 96000);
        expect (Shaping::isFinite (ir));

        beginTest ("decays: start much louder than end");
        const int part = ir.getNumSamples() / 10;
        const double early = rms (ir.getReadPointer (0, part / 2), part);
        const double late  = rms (ir.getReadPointer (0, ir.getNumSamples() - 2 * part), part);
        expectGreaterThan (juce::Decibels::gainToDecibels (early / late), 25.0);

        beginTest ("left and right are decorrelated");
        double lr = 0, ll = 0, rr = 0;
        for (int i = 0; i < ir.getNumSamples(); ++i)
        {
            const double l = ir.getSample (0, i), r = ir.getSample (1, i);
            lr += l * r; ll += l * l; rr += r * r;
        }
        expectLessThan (std::abs (lr / std::sqrt (ll * rr)), 0.2);

        beginTest ("tail gets darker (fewer zero crossings at the end)");
        auto crossings = [&] (int start, int len)
        {
            int c = 0;
            for (int i = start + 1; i < start + len; ++i)
                if ((ir.getSample (0, i - 1) < 0) != (ir.getSample (0, i) < 0)) ++c;
            return c;
        };
        expectGreaterThan (crossings (part / 2, part), 2 * crossings (ir.getNumSamples() - 3 * part, part));
    }
};

static ImpulseTest impulseTest;

//==============================================================================
struct ShapingTest : juce::UnitTest
{
    ShapingTest() : juce::UnitTest ("Shaping", "vibe") {}

    void runTest() override
    {
        beginTest ("build curve keeps the end points and is neutral at 0");
        for (double c : { -1.0, -0.3, 0.0, 0.5, 1.0 })
        {
            expectWithinAbsoluteError (Shaping::buildCurveGainDb (0.0, c), 0.0, 1.0e-9);
            expectWithinAbsoluteError (Shaping::buildCurveGainDb (1.0, c), 0.0, 1.0e-9);
        }
        expectWithinAbsoluteError (Shaping::buildCurveGainDb (0.5, 0.0), 0.0, 1.0e-9);
        expectLessThan (Shaping::buildCurveGainDb (0.5, 1.0), -3.0);      // later swell = quieter middle
        expectGreaterThan (Shaping::buildCurveGainDb (0.5, -1.0), 3.0);   // earlier swell = louder middle

        beginTest ("curve handle mapping is invertible");
        for (double c : { -0.9, -0.2, 0.0, 0.4, 0.95 })
            expectWithinAbsoluteError (Shaping::curveFromDisplayHeight (Shaping::buildCurveDisplay (0.5, c)), c, 1.0e-6);

        beginTest ("note lengths");
        expectWithinAbsoluteError (Shaping::noteSeconds (120.0, 8), 0.25, 1.0e-9);
        expectWithinAbsoluteError (Shaping::noteSeconds (120.0, 16), 0.125, 1.0e-9);
        expectWithinAbsoluteError (Shaping::noteSeconds (120.0, 8, true), 0.375, 1.0e-9);
        expectWithinAbsoluteError (Shaping::noteSeconds (120.0, 8, false, true), 0.25 * 2.0 / 3.0, 1.0e-9);

        beginTest ("tremolo peaks on the grid, deeper towards the end");
        expectWithinAbsoluteError (Shaping::tremoloGain (1.0, 0.0, 0.25), 1.0, 1.0e-9);
        const double troughEarly = Shaping::tremoloGain (0.1, 0.125, 0.25);
        const double troughLate  = Shaping::tremoloGain (0.95, 0.125, 0.25);
        expectGreaterThan (troughEarly, troughLate);
        expectLessThan (troughLate, 0.1);

        beginTest ("reverse and level matching");
        juce::AudioBuffer<float> b (2, 100);
        for (int i = 0; i < 100; ++i) { b.setSample (0, i, (float) i); b.setSample (1, i, (float) -i); }
        Shaping::reverse (b);
        expectEquals (b.getSample (0, 0), 99.0f);
        expectEquals (b.getSample (1, 99), 0.0f);

        juce::AudioBuffer<float> loud (2, 48000);
        for (int i = 0; i < 48000; ++i) { const float v = 0.9f * std::sin (i * 0.05f); loud.setSample (0, i, v); loud.setSample (1, i, v); }
        Shaping::matchLevel (loud, 48000.0, 1.0f, 0.0, -1.0);
        expectLessThan (loud.getMagnitude (0, 48000), juce::Decibels::decibelsToGain (-1.0f) + 1.0e-5f);
    }
};

static ShapingTest shapingTest;

//==============================================================================
struct SyllableTest : juce::UnitTest
{
    SyllableTest() : juce::UnitTest ("SyllableDetector", "vibe") {}

    void runTest() override
    {
        const double sr = 48000.0;
        auto audio = noiseBurst (sr, { { 0.10, 0.15 }, { 0.37, 0.20 } }, 0.7);

        beginTest ("finds two syllables with padding");
        const auto segs = SyllableDetector::detect (audio, sr);
        expectEquals ((int) segs.size(), 2);
        if (segs.size() == 2)
        {
            expectWithinAbsoluteError (segs[0].getStart() / sr, 0.10 - 0.012, 0.012);
            expectWithinAbsoluteError (segs[0].getEnd() / sr,   0.25 + 0.012, 0.012);
            expectWithinAbsoluteError (segs[1].getStart() / sr, 0.37 - 0.012, 0.012);
        }

        beginTest ("short gaps are merged, short blips dropped");
        auto merged = noiseBurst (sr, { { 0.10, 0.10 }, { 0.23, 0.10 }, { 0.5, 0.01 } }, 0.7);
        expectEquals ((int) SyllableDetector::detect (merged, sr).size(), 1);

        beginTest ("default selection is the first syllable");
        auto take = Take::fromBuffer (audio, audio.getNumSamples(), sr);
        const auto sel = SyllableDetector::defaultSelection (*take);
        expectWithinAbsoluteError (sel.start * 0.7, 0.088, 0.012);
        expectWithinAbsoluteError (sel.end * 0.7, 0.262, 0.012);

        beginTest ("default selection skips a quiet sound before the word");
        auto withIntro = noiseBurst (sr, { { 0.0, 0.12 }, { 0.40, 0.20 } }, 0.8);
        withIntro.applyGain (0, (int) (0.2 * sr), juce::Decibels::decibelsToGain (-20.0f)); // quiet intro
        auto introTake = Take::fromBuffer (withIntro, withIntro.getNumSamples(), sr);
        const auto introSel = SyllableDetector::defaultSelection (*introTake);
        expectWithinAbsoluteError (introSel.start * 0.8, 0.40 - 0.012, 0.012);
    }
};

static SyllableTest syllableTest;

//==============================================================================
struct CaptureTest : juce::UnitTest
{
    CaptureTest() : juce::UnitTest ("CaptureEngine", "vibe") {}

    static void feed (CaptureEngine& c, double sr, double seconds, float level, int playing = -1)
    {
        juce::AudioBuffer<float> block (2, 512);
        int remaining = (int) (seconds * sr);
        int phase = 0;

        while (remaining > 0)
        {
            const int n = juce::jmin (512, remaining);
            for (int i = 0; i < n; ++i)
            {
                const float v = level * std::sin (0.05f * (float) phase++);
                block.setSample (0, i, v);
                block.setSample (1, i, v);
            }
            c.process (block.getArrayOfReadPointers(), 2, n, playing);
            remaining -= n;
        }
    }

    void runTest() override
    {
        const double sr = 48000.0;

        beginTest ("records the next thing that plays");
        {
            CaptureEngine c;
            c.prepare (sr);
            feed (c, sr, 0.3, 0.0f);
            expect (! c.isRecording());
            feed (c, sr, 0.4, 0.25f);
            expect (c.isRecording());
            feed (c, sr, 1.5, 0.0f);
            expect (! c.isRecording());

            auto take = c.popFinishedTake();
            expect (take != nullptr);
            if (take != nullptr)
            {
                expectWithinAbsoluteError (take->getLengthSeconds(), 0.08 + 0.4 + 0.08, 0.02);
                expectEquals (take->sampleRate, sr);
            }
            expect (c.popFinishedTake() == nullptr);
        }

        beginTest ("INPUT CLOSED records nothing");
        {
            CaptureEngine c;
            c.prepare (sr);
            c.setInputOpen (false);
            feed (c, sr, 0.5, 0.25f);
            feed (c, sr, 1.2, 0.0f);
            expect (c.popFinishedTake() == nullptr);
        }

        beginTest ("stopping the transport ends the take");
        {
            CaptureEngine c;
            c.prepare (sr);
            feed (c, sr, 0.5, 0.25f, 1);
            feed (c, sr, 0.05, 0.25f, 0);
            expect (! c.isRecording());
            expect (c.popFinishedTake() != nullptr);
        }

        beginTest ("10 s limit, then waits for a pause");
        {
            CaptureEngine c;
            c.prepare (sr);
            feed (c, sr, 12.0, 0.25f);
            auto take = c.popFinishedTake();
            expect (take != nullptr);
            if (take != nullptr)
                expectWithinAbsoluteError (take->getLengthSeconds(), 10.0, 0.01);
            expect (! c.isRecording());   // the rest of the phrase is not a new take
        }

        beginTest ("tiny clicks are ignored");
        {
            CaptureEngine c;
            c.prepare (sr);
            feed (c, sr, 0.01, 0.25f);
            feed (c, sr, 1.2, 0.0f);
            expect (c.popFinishedTake() == nullptr);
        }
    }
};

static CaptureTest captureTest;

//==============================================================================
struct SerializerTest : juce::UnitTest
{
    SerializerTest() : juce::UnitTest ("TakeSerializer + WAV export", "vibe") {}

    void runTest() override
    {
        const double sr = 44100.0;
        auto audio = noiseBurst (sr, { { 0.05, 0.3 } }, 0.5);
        auto take = Take::fromBuffer (audio, audio.getNumSamples(), sr);

        beginTest ("FLAC round trip");
        const auto block = TakeSerializer::encode (*take);
        expectGreaterThan ((int) block.getSize(), 100);
        auto back = TakeSerializer::decode (block);
        expect (back != nullptr);
        if (back != nullptr)
        {
            expectEquals (back->getNumSamples(), take->getNumSamples());
            expectEquals (back->sampleRate, sr);
            float maxErr = 0.0f;
            for (int i = 0; i < take->getNumSamples(); ++i)
                maxErr = juce::jmax (maxErr, std::abs (back->audio.getSample (0, i) - take->audio.getSample (0, i)));
            expectLessThan (maxErr, 1.0e-5f);
        }

        beginTest ("24-bit stereo WAV");
        const auto file = juce::File::createTempFile (".wav");
        expect (ClipExporter::writeWav (file, take->audio, sr, 24));

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        expect (reader != nullptr);
        if (reader != nullptr)
        {
            expectEquals ((int) reader->numChannels, 2);
            expectEquals ((int) reader->bitsPerSample, 24);
            expectEquals ((int) reader->lengthInSamples, take->getNumSamples());
        }
        reader.reset();
        file.deleteFile();

        beginTest ("safe file names");
        expect (! ClipExporter::makeSafeFileName ("a/b:c*d").containsAnyOf ("/:*"));
    }
};

static SerializerTest serializerTest;

//==============================================================================
struct PreviewTest : juce::UnitTest
{
    PreviewTest() : juce::UnitTest ("PreviewPlayer", "vibe") {}

    void runTest() override
    {
        beginTest ("plays a buffer to the end and stops");
        PreviewPlayer p;
        p.prepare (48000.0);
        auto buf = std::make_unique<juce::AudioBuffer<float>> (2, 4800);
        for (int i = 0; i < 4800; ++i) { buf->setSample (0, i, 0.5f); buf->setSample (1, i, 0.5f); }
        p.setBuffer (PreviewPlayer::Source::fx, std::move (buf), 48000.0);
        p.play (PreviewPlayer::Source::fx);

        juce::AudioBuffer<float> out (2, 512);
        double energy = 0.0;
        for (int block = 0; block < 20; ++block)
        {
            out.clear();
            p.process (out, 512);
            energy += out.getRMSLevel (0, 0, 512);
        }

        expectGreaterThan (energy, 0.5);
        expect (! p.isPlaying());
    }
};

static PreviewTest previewTest;
