#include "PitchShifter.h"
#include "ChoppaDsp.h"

namespace choppa
{

namespace
{
    constexpr double minHz = 70.0;
    constexpr double maxHz = 900.0;
    constexpr double unvoicedHz = 180.0;   // grain spacing for s, t, breath

    /** YIN cumulative mean normalised difference of the frame starting at x (needs window + maxLag + 2 samples). */
    void yinCurve (const float* x, int window, int maxLag, std::vector<double>& cmnd)
    {
        std::vector<double> d ((size_t) maxLag + 2, 0.0);

        for (int tau = 1; tau <= maxLag + 1; ++tau)
        {
            double sum = 0.0;
            for (int j = 0; j < window; ++j)
            {
                const double diff = (double) x[j] - (double) x[j + tau];
                sum += diff * diff;
            }
            d[(size_t) tau] = sum;
        }

        cmnd.assign (d.size(), 1.0);
        double running = 0.0;
        for (int tau = 1; tau <= maxLag + 1; ++tau)
        {
            running += d[(size_t) tau];
            cmnd[(size_t) tau] = running > 0.0 ? d[(size_t) tau] * tau / running : 1.0;
        }
    }

    /** Fractional position of the dip at `tau` (parabolic interpolation). */
    double refine (const std::vector<double>& cmnd, int tau)
    {
        if (tau <= 0 || tau + 1 >= (int) cmnd.size())
            return tau;

        const double a = cmnd[(size_t) tau - 1], b = cmnd[(size_t) tau], c = cmnd[(size_t) tau + 1];
        const double denom = a - 2.0 * b + c;
        return tau + (std::abs (denom) > 1.0e-12 ? juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / denom) : 0.0);
    }

    /** Clear pitch: the first dip under the threshold (avoids octave errors). 0 = none. */
    double strictPeriod (const std::vector<double>& cmnd, int minLag, int maxLag, double threshold)
    {
        for (int tau = minLag; tau <= maxLag; ++tau)
        {
            if (cmnd[(size_t) tau] < threshold)
            {
                while (tau + 1 <= maxLag && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau])
                    ++tau;
                return refine (cmnd, tau);
            }
        }

        return 0.0;
    }

    /** Weaker pitch close to a known period (continues a voiced run into its soft edges). */
    double periodNear (const std::vector<double>& cmnd, double expected, int minLag, int maxLag, double threshold)
    {
        const int lo = juce::jmax (minLag, (int) std::floor (expected * 0.8));
        const int hi = juce::jmin (maxLag, (int) std::ceil (expected * 1.25));
        if (lo > hi)
            return 0.0;

        int best = lo;
        for (int tau = lo + 1; tau <= hi; ++tau)
            if (cmnd[(size_t) tau] < cmnd[(size_t) best])
                best = tau;

        return cmnd[(size_t) best] < threshold ? refine (cmnd, best) : 0.0;
    }

    std::vector<float> lowpassDecimate (const std::vector<float>& x, double sampleRate, int factor)
    {
        if (factor <= 1)
            return x;

        auto y = x;
        for (int stage = 0; stage < 2; ++stage)
        {
            Dsp::Biquad lp;
            lp.set (Dsp::Biquad::Type::lowpass, sampleRate, 4000.0, 0.7071);
            lp.process (y.data(), (int) y.size());
        }

        std::vector<float> out (y.size() / (size_t) factor);
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = y[i * (size_t) factor];
        return out;
    }
}

//==============================================================================
double PitchShifter::detectPitch (const float* x, int n, double sr)
{
    const int minLag = (int) std::floor (sr / maxHz);
    const int maxLag = (int) std::ceil (sr / minHz);
    const int window = juce::jmin (maxLag, n - maxLag - 2);

    if (window < minLag * 2)
        return 0.0;

    std::vector<double> cmnd;
    yinCurve (x + (n - window - maxLag - 2) / 2, window, maxLag, cmnd);
    double period = strictPeriod (cmnd, minLag, maxLag, 0.12);

    if (period <= 0.0)
    {
        int best = minLag;
        for (int tau = minLag; tau <= maxLag; ++tau)
            if (cmnd[(size_t) tau] < cmnd[(size_t) best])
                best = tau;
        period = cmnd[(size_t) best] < 0.3 ? refine (cmnd, best) : 0.0;
    }

    return period > 0.0 ? sr / period : 0.0;
}

void PitchShifter::analyse (const std::vector<float>& signal, double sr, const std::function<bool()>& shouldAbort)
{
    reset();
    const auto& input = signal;
    length = (int) signal.size();
    sampleRate = sr;

    const int n = length;
    if (n < 16 || sr <= 0.0)
    {
        analysed = true;
        return;
    }

    // 1. pitch track on a decimated copy (pitch is below 1 kHz, this is 4x cheaper)
    const int factor = sr > 30000.0 ? 2 : 1;
    const auto y = lowpassDecimate (input, sr, factor);
    const double srD = sr / factor;
    const int ny = (int) y.size();
    const int minLag = (int) std::floor (srD / maxHz);
    const int maxLag = (int) std::ceil (srD / minHz);
    const int window = maxLag;
    const int frameLength = window + maxLag + 2;
    const int hop = juce::jmax (1, (int) std::round (0.005 * srD));

    float peak = 0.0f;
    for (auto v : y)
        peak = juce::jmax (peak, std::abs (v));

    std::vector<double> framePeriods;   // original samples, 0 = unvoiced

    if (ny >= frameLength && peak > 1.0e-6f)
    {
        std::vector<std::vector<double>> curves;
        std::vector<double> rms;

        for (int centre = 0; centre < ny; centre += hop)
        {
            if (shouldAbort && (curves.size() % 16) == 0 && shouldAbort())
                return;

            const int start = juce::jlimit (0, ny - frameLength, centre - frameLength / 2);

            double energy = 0.0;
            for (int j = 0; j < window; ++j)
                energy += (double) y[(size_t) (start + j)] * y[(size_t) (start + j)];
            rms.push_back (std::sqrt (energy / window));

            curves.emplace_back();
            yinCurve (y.data() + start, window, maxLag, curves.back());
        }

        const size_t numFrames = curves.size();
        std::vector<double> lag (numFrames, 0.0);

        // pass 1: clear pitch only
        for (size_t f = 0; f < numFrames; ++f)
            if (rms[f] > 0.03 * peak)
                lag[f] = strictPeriod (curves[f], minLag, maxLag, 0.15);

        // median of 3 against single octave jumps
        auto smoothed = lag;
        for (size_t i = 1; i + 1 < numFrames; ++i)
        {
            const double a = lag[i - 1], b = lag[i], c = lag[i + 1];
            if (a > 0.0 && b > 0.0 && c > 0.0)
                smoothed[i] = std::max (std::min (a, b), std::min (std::max (a, b), c));
        }
        lag = std::move (smoothed);

        // pass 2: follow each voiced run into its softer edges (vowel onsets and decays)
        for (bool changed = true; changed;)
        {
            changed = false;
            for (size_t f = 0; f < numFrames; ++f)
            {
                if (lag[f] > 0.0 || rms[f] <= 0.05 * peak)
                    continue;

                const double neighbour = (f > 0 && lag[f - 1] > 0.0) ? lag[f - 1]
                                       : (f + 1 < numFrames && lag[f + 1] > 0.0) ? lag[f + 1] : 0.0;
                if (neighbour <= 0.0)
                    continue;

                const double p = periodNear (curves[f], neighbour, minLag, maxLag, 0.5);
                if (p > 0.0)
                {
                    lag[f] = p;
                    changed = true;
                }
            }
        }

        for (auto l : lag)
            framePeriods.push_back (l * factor);
    }

    // a smoothed copy to find the main peak of every pulse (formant ringing has many small peaks)
    std::vector<float> smooth (input);
    {
        Dsp::Biquad lp;
        lp.set (Dsp::Biquad::Type::lowpass, sr, 900.0, 0.7071);
        lp.process (smooth.data(), (int) smooth.size());
    }

    const double hopOriginal = (double) hop * factor;
    const double unvoicedPeriod = sr / unvoicedHz;

    auto periodAt = [&] (double pos, bool& isVoiced)
    {
        isVoiced = false;
        if (framePeriods.empty())
            return unvoicedPeriod;

        const int f = juce::jlimit (0, (int) framePeriods.size() - 1, (int) std::round (pos / hopOriginal));
        const double p = framePeriods[(size_t) f];
        isVoiced = p > 0.0;
        return isVoiced ? p : unvoicedPeriod;
    };

    // 2. pitch marks, one per period, on the main peak of each pulse
    bool v = false;
    double t = 0.5 * periodAt (0.0, v);
    int lastMark = -1000000;

    while (t < n)
    {
        const double p = periodAt (t, v);
        int m = (int) std::round (t);

        if (v)
        {
            const int lo = juce::jmax (juce::jmax (0, (int) std::round (t - 0.25 * p)), lastMark + (int) std::round (0.6 * p));
            const int hi = juce::jmin (n - 1, (int) std::round (t + 0.25 * p));

            if (lo <= hi)
            {
                m = lo;
                for (int i = lo + 1; i <= hi; ++i)
                    if (smooth[(size_t) i] > smooth[(size_t) m])
                        m = i;
            }
        }

        m = juce::jlimit (0, n - 1, m);
        if (m <= lastMark)
            m = lastMark + 1;
        if (m >= n)
            break;

        marks.push_back (m);
        periods.push_back (p);
        voiced.push_back (v);
        lastMark = m;
        t = m + p;
    }

    analysed = true;
}

std::vector<float> PitchShifter::synthesise (const std::vector<float>& x, const std::vector<double>& markPos,
                                             const std::vector<double>& markPeriods, const std::vector<bool>& markVoiced,
                                             double pitchRatio, double timeRatio, int outLength)
{
    std::vector<float> out ((size_t) juce::jmax (0, outLength), 0.0f);
    std::vector<float> weight (out.size(), 0.0f);
    const int n = (int) x.size();
    const size_t numMarks = markPos.size();

    if (numMarks == 0 || outLength <= 0)
    {
        for (int i = 0; i < juce::jmin (n, outLength); ++i)
            out[(size_t) i] = x[(size_t) i];
        return out;
    }

    double maxPeriod = 0.0;
    for (auto p : markPeriods)
        maxPeriod = juce::jmax (maxPeriod, p);

    double ts = markPos.front() * timeRatio;
    size_t idx = 0;

    while (ts < outLength + maxPeriod)
    {
        const double ta = ts / timeRatio;
        while (idx + 1 < numMarks && std::abs (markPos[idx + 1] - ta) <= std::abs (markPos[idx] - ta))
            ++idx;

        const double p = markPeriods[idx];
        const int half = juce::jmax (2, (int) std::round (p));
        const int ca = (int) std::round (markPos[idx]);
        const int cs = (int) std::round (ts);

        for (int k = -half; k <= half; ++k)
        {
            const int a = ca + k, s = cs + k;
            if (a < 0 || a >= n || s < 0 || s >= outLength)
                continue;

            const float w = (float) (0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * k / half));
            out[(size_t) s] += x[(size_t) a] * w;
            weight[(size_t) s] += w;
        }

        ts += juce::jmax (1.0, markVoiced[idx] ? p / pitchRatio : p);
    }

    // more overlap when going up: keep the level. Going down the gaps make the new pitch.
    const float floorWeight = pitchRatio >= 1.0 ? 0.85f : 1.0f;
    for (size_t i = 0; i < out.size(); ++i)
        out[i] /= juce::jmax (floorWeight, weight[i]);

    return out;
}

std::vector<float> PitchShifter::process (const std::vector<float>& input, double pitchRatio, double formantRatio) const
{
    const int n = (int) input.size();
    pitchRatio = juce::jlimit (0.2, 5.0, pitchRatio);
    formantRatio = juce::jlimit (0.2, 5.0, formantRatio);

    if (n == 0 || n != length || (std::abs (pitchRatio - 1.0) < 1.0e-4 && std::abs (formantRatio - 1.0) < 1.0e-4) || marks.empty())
        return input;

    std::vector<double> markPos (marks.size()), markPeriods (periods);
    for (size_t i = 0; i < marks.size(); ++i)
        markPos[i] = marks[i];

    if (std::abs (formantRatio - 1.0) < 1.0e-4)
        return synthesise (input, markPos, markPeriods, voiced, pitchRatio, 1.0, n);

    // formants: resample (moves pitch and formants), then PSOLA puts the pitch where it should be
    const auto moved = Dsp::resample (input, sampleRate, formantRatio);
    for (size_t i = 0; i < markPos.size(); ++i)
    {
        markPos[i] /= formantRatio;
        markPeriods[i] /= formantRatio;
    }

    return synthesise (moved, markPos, markPeriods, voiced, pitchRatio / formantRatio, formantRatio, n);
}

} // namespace choppa
