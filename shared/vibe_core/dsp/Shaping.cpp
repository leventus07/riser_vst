namespace vibe
{
namespace Shaping
{

void reverse (juce::AudioBuffer<float>& buffer)
{
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        float* d = buffer.getWritePointer (ch);
        std::reverse (d, d + buffer.getNumSamples());
    }
}

void fadeIn (juce::AudioBuffer<float>& buffer, int numSamples)
{
    numSamples = juce::jmin (numSamples, buffer.getNumSamples());
    if (numSamples <= 0)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * i / numSamples));
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }
}

void fadeOut (juce::AudioBuffer<float>& buffer, int numSamples)
{
    const int n = buffer.getNumSamples();
    numSamples = juce::jmin (numSamples, n);
    if (numSamples <= 0)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * i / numSamples));
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.getWritePointer (ch)[n - 1 - i] *= g;
    }
}

std::vector<float> monoSum (const juce::AudioBuffer<float>& buffer, juce::Range<int> range)
{
    range = range.getIntersectionWith ({ 0, buffer.getNumSamples() });
    std::vector<float> out ((size_t) range.getLength(), 0.0f);

    const int numCh = buffer.getNumChannels();
    if (numCh == 0)
        return out;

    for (int ch = 0; ch < numCh; ++ch)
    {
        const float* d = buffer.getReadPointer (ch, range.getStart());
        for (size_t i = 0; i < out.size(); ++i)
            out[i] += d[i];
    }

    const float scale = 1.0f / (float) numCh;
    for (auto& v : out)
        v *= scale;

    return out;
}

//==============================================================================
static constexpr double curveStrength = 3.5;

/** Bends the straight line f(v) = v. v = distance to the word (0 = at the word, 1 = clip start).
    curve > 0: f > v (stays quiet longer, swells late). curve < 0: f < v (swells early).
    The slope stays finite, so the last moments before the word are only gently changed. */
static double curveShape (double v, double curve) noexcept
{
    const double k = -curveStrength * juce::jlimit (-1.0, 1.0, curve);
    v = juce::jlimit (0.0, 1.0, v);

    if (std::abs (k) < 1.0e-6)
        return v;

    return std::expm1 (k * v) / std::expm1 (k);
}

double buildCurveGainDb (double u, double curve, double rangeDb) noexcept
{
    const double v = 1.0 - juce::jlimit (0.0, 1.0, u);     // distance to the word
    return -rangeDb * (curveShape (v, curve) - v);
}

void applyBuildCurve (juce::AudioBuffer<float>& buffer, double curve, double rangeDb)
{
    const int n = buffer.getNumSamples();
    if (n <= 1 || std::abs (curve) < 1.0e-4)
        return;

    for (int i = 0; i < n; ++i)
    {
        const double u = (double) i / (n - 1);
        const float g = (float) juce::Decibels::decibelsToGain (buildCurveGainDb (u, curve, rangeDb), -200.0);

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }
}

double buildCurveDisplay (double u, double curve) noexcept
{
    return 1.0 - curveShape (1.0 - juce::jlimit (0.0, 1.0, u), curve);
}

double curveFromDisplayHeight (double yAtMiddle) noexcept
{
    // At u = 0.5: f(0.5) = 1 / (e^(k/2) + 1) = 1 - y  ->  k = 2 ln (y / (1 - y)),  curve = -k / strength
    const double y = juce::jlimit (0.01, 0.99, yAtMiddle);
    return juce::jlimit (-1.0, 1.0, -2.0 * std::log (y / (1.0 - y)) / curveStrength);
}

//==============================================================================
double tremoloGain (double u, double secondsToEnd, double noteSeconds) noexcept
{
    u = juce::jlimit (0.0, 1.0, u);
    const double depth = 0.30 + 0.65 * u;
    const double x = secondsToEnd / juce::jmax (1.0e-4, noteSeconds);
    const double pulse = 0.5 + 0.5 * std::cos (juce::MathConstants<double>::twoPi * x);
    return 1.0 - depth + depth * std::pow (pulse, 1.0 + 5.0 * u);
}

void applyTremolo (juce::AudioBuffer<float>& buffer, double sampleRate, double noteSeconds)
{
    const int n = buffer.getNumSamples();
    if (n <= 1 || sampleRate <= 0.0 || noteSeconds <= 0.0)
        return;

    for (int i = 0; i < n; ++i)
    {
        const double u = (double) i / (n - 1);
        const double toEnd = (double) (n - 1 - i) / sampleRate;
        const float g = (float) tremoloGain (u, toEnd, noteSeconds);

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }
}

double noteSeconds (double bpm, int denominator, bool dotted, bool triplet) noexcept
{
    bpm = bpm > 1.0 ? bpm : 120.0;
    double s = 60.0 / bpm * 4.0 / juce::jmax (1, denominator);
    if (dotted)  s *= 1.5;
    if (triplet) s *= 2.0 / 3.0;
    return s;
}

//==============================================================================
float peakShortTermRms (const juce::AudioBuffer<float>& buffer, double sampleRate,
                        juce::Range<int> range, double windowSeconds)
{
    range = range.getIntersectionWith ({ 0, buffer.getNumSamples() });
    const int win = juce::jmax (1, (int) std::round (windowSeconds * sampleRate));
    const auto mono = monoSum (buffer, range);
    const int n = (int) mono.size();

    if (n == 0)
        return 0.0f;

    // sliding window, hop = win / 4
    const int hop = juce::jmax (1, win / 4);
    double best = 0.0;

    for (int start = 0; start < juce::jmax (1, n - win + 1); start += hop)
    {
        const int len = juce::jmin (win, n - start);
        double sum = 0.0;
        for (int i = 0; i < len; ++i)
            sum += (double) mono[(size_t) (start + i)] * mono[(size_t) (start + i)];

        best = juce::jmax (best, sum / juce::jmax (1, len));
    }

    return (float) std::sqrt (best);
}

float peakShortTermRms (const juce::AudioBuffer<float>& buffer, double sampleRate, double windowSeconds)
{
    return peakShortTermRms (buffer, sampleRate, { 0, buffer.getNumSamples() }, windowSeconds);
}

void matchLevel (juce::AudioBuffer<float>& buffer, double sampleRate, float referenceRms,
                 double offsetDb, double ceilingDb)
{
    const float current = peakShortTermRms (buffer, sampleRate);

    if (current > 1.0e-9f && referenceRms > 1.0e-9f)
        buffer.applyGain ((float) (referenceRms / current * juce::Decibels::decibelsToGain (offsetDb)));

    const float peak = buffer.getMagnitude (0, buffer.getNumSamples());
    const float ceiling = juce::Decibels::decibelsToGain ((float) ceilingDb);

    if (peak > ceiling)
        buffer.applyGain (ceiling / peak);
}

bool isFinite (const juce::AudioBuffer<float>& buffer)
{
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        const float* d = buffer.getReadPointer (ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            if (! std::isfinite (d[i]))
                return false;
    }

    return true;
}

} // namespace Shaping
} // namespace vibe
