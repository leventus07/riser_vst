namespace vibe
{
namespace OfflineFilters
{

void apply (juce::AudioBuffer<float>& buffer, double sampleRate, Type type,
            const CutoffCurve& cutoff, double q, int stages)
{
    const int n = buffer.getNumSamples();
    if (n <= 0 || sampleRate <= 0.0)
        return;

    const double nyquistSafe = 0.45 * sampleRate;
    const double k = 1.0 / juce::jmax (0.05, q);
    const double invN = n > 1 ? 1.0 / (double) (n - 1) : 0.0;

    // The coefficient is recomputed every few samples, which is smooth enough for
    // slow sweeps and much cheaper than tan() per sample.
    constexpr int coeffInterval = 16;

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        std::vector<SVF> filters ((size_t) juce::jmax (1, stages));
        float* d = buffer.getWritePointer (ch);
        double g = 0.0;

        for (int i = 0; i < n; ++i)
        {
            if (i % coeffInterval == 0)
            {
                const double fc = juce::jlimit (5.0, nyquistSafe, cutoff (i * invN));
                g = std::tan (juce::MathConstants<double>::pi * fc / sampleRate);
            }

            double v = d[i];
            for (auto& f : filters)
                v = f.process (v, g, k, type);

            d[i] = (float) v;
        }
    }
}

void applyStatic (juce::AudioBuffer<float>& buffer, double sampleRate, Type type,
                  double cutoffHz, double q, int stages)
{
    apply (buffer, sampleRate, type, [cutoffHz] (double) { return cutoffHz; }, q, stages);
}

void applyPeak (juce::AudioBuffer<float>& buffer, double sampleRate, double freqHz, double q, double gainDb)
{
    if (buffer.getNumSamples() <= 0 || sampleRate <= 0.0)
        return;

    // RBJ cookbook peaking EQ, direct form 1 in double precision.
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, 0.45 * sampleRate, freqHz) / sampleRate;
    const double alpha = std::sin (w0) / (2.0 * juce::jmax (0.05, q));
    const double cosw = std::cos (w0);

    const double a0 = 1.0 + alpha / A;
    const double b0 = (1.0 + alpha * A) / a0;
    const double b1 = (-2.0 * cosw) / a0;
    const double b2 = (1.0 - alpha * A) / a0;
    const double a1 = (-2.0 * cosw) / a0;
    const double a2 = (1.0 - alpha / A) / a0;

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        float* d = buffer.getWritePointer (ch);
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const double x0 = d[i];
            const double y0 = b0 * x0 + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x0;
            y2 = y1; y1 = y0;
            d[i] = (float) y0;
        }
    }
}

} // namespace OfflineFilters
} // namespace vibe
