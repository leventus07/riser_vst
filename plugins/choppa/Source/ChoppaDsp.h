#pragma once

#include <vibe_core/vibe_core.h>

namespace choppa
{

/** Small mono building blocks for the offline stutter renderer. */
namespace Dsp
{
    /** RBJ biquad (direct form 1, double precision). */
    struct Biquad
    {
        enum class Type { lowpass, highpass, allpass };

        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;

        void set (Type type, double sampleRate, double frequency, double q) noexcept
        {
            frequency = juce::jlimit (5.0, sampleRate * 0.49, frequency);
            const double w0 = juce::MathConstants<double>::twoPi * frequency / sampleRate;
            const double cosW = std::cos (w0);
            const double alpha = std::sin (w0) / (2.0 * juce::jmax (0.01, q));
            double nb0, nb1, nb2;
            const double na0 = 1.0 + alpha, na1 = -2.0 * cosW, na2 = 1.0 - alpha;

            switch (type)
            {
                case Type::lowpass:  nb0 = (1.0 - cosW) * 0.5; nb1 = 1.0 - cosW;    nb2 = nb0; break;
                case Type::highpass: nb0 = (1.0 + cosW) * 0.5; nb1 = -(1.0 + cosW); nb2 = nb0; break;
                case Type::allpass:
                default:             nb0 = 1.0 - alpha;        nb1 = -2.0 * cosW;   nb2 = 1.0 + alpha; break;
            }

            b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0;
            a1 = na1 / na0; a2 = na2 / na0;
        }

        void reset() noexcept { x1 = x2 = y1 = y2 = 0.0; }

        inline double process (double x) noexcept
        {
            const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x;
            y2 = y1; y1 = y;
            return y;
        }

        void process (float* data, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
                data[i] = (float) process ((double) data[i]);
        }
    };

    /** Web Audio's BiquadFilterNode takes Q in dB for low/high pass. Q = 1 dB -> linear Q. */
    inline double webAudioQ (double qDb) noexcept { return std::pow (10.0, qDb / 20.0); }

    /** 4-point cubic (Catmull-Rom) read at a fractional position. Outside = 0. */
    inline float readCubic (const float* x, int n, double pos) noexcept
    {
        const int i = (int) std::floor (pos);
        const float t = (float) (pos - i);
        auto at = [&] (int k) { return k >= 0 && k < n ? x[k] : 0.0f; };
        const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    /** Low pass before reading faster than 1:1, so the higher copies don't alias. */
    inline void antiAlias (std::vector<float>& x, double sampleRate, double speed)
    {
        if (speed <= 1.05)
            return;

        const double cutoff = juce::jlimit (1000.0, sampleRate * 0.45, 0.45 * sampleRate / speed);
        for (int stage = 0; stage < 2; ++stage)
        {
            Biquad f;
            f.set (Biquad::Type::lowpass, sampleRate, cutoff, 0.7071);
            f.process (x.data(), (int) x.size());
        }
    }

    /** Plays x at a fixed speed (speed 2 = one octave up and half as long). */
    inline std::vector<float> resample (const std::vector<float>& input, double sampleRate, double speed)
    {
        speed = juce::jlimit (0.05, 16.0, speed);
        auto x = input;
        antiAlias (x, sampleRate, speed);

        const int n = (int) x.size();
        const int outLength = juce::jmax (1, (int) std::floor ((n - 1) / speed) + 1);
        std::vector<float> out ((size_t) outLength);

        for (int i = 0; i < outLength; ++i)
            out[(size_t) i] = readCubic (x.data(), n, i * speed);

        return out;
    }

    /** Web Audio StereoPannerNode for a stereo input. In the centre both sides pass unchanged;
        panning to one side moves the other side over to it (balance with cross-feed):
            outL = ll * inL + rl * inR
            outR = lr * inL + rr * inR */
    struct PanMatrix
    {
        float ll = 1.0f, rl = 0.0f, lr = 0.0f, rr = 1.0f;

        static PanMatrix forPan (double pan) noexcept
        {
            pan = juce::jlimit (-1.0, 1.0, pan);
            const double halfPi = juce::MathConstants<double>::halfPi;
            PanMatrix m;

            if (pan <= 0.0)
            {
                const double x = pan + 1.0;
                m.ll = 1.0f;  m.rl = (float) std::cos (x * halfPi);
                m.lr = 0.0f;  m.rr = (float) std::sin (x * halfPi);
            }
            else
            {
                m.ll = (float) std::cos (pan * halfPi);  m.rl = 0.0f;
                m.lr = (float) std::sin (pan * halfPi);  m.rr = 1.0f;
            }

            return m;
        }

        inline float left (float l, float r) const noexcept  { return ll * l + rl * r; }
        inline float right (float l, float r) const noexcept { return lr * l + rr * r; }
    };
}

} // namespace choppa
