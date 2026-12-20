namespace vibe
{

double ReverbImpulse::decayAt (const Settings& s, double f) noexcept
{
    const double ratio = f / juce::jmax (1.0, s.dampingHz);
    const double factor = ratio > 1.0 ? std::pow (ratio, -s.dampingSlope) : 1.0;
    return juce::jmax (0.02, s.decaySeconds * factor);
}

juce::AudioBuffer<float> ReverbImpulse::make (const Settings& s, double sampleRate)
{
    const int n = juce::jmax (64, (int) std::round (s.lengthSeconds * sampleRate));

    // ~21 ms frames, 75 % overlap
    const int order = juce::jlimit (8, 13, (int) std::round (std::log2 (sampleRate * 0.0213)));
    const int frame = 1 << order;
    const int hop = frame / 4;
    const int bins = frame / 2;

    juce::dsp::FFT fft (order);

    // static part of the spectrum: low cut (12 dB/oct) and a soft high cut (6 dB/oct)
    std::vector<double> tone ((size_t) bins + 1, 0.0), decayRate ((size_t) bins + 1, 0.0);
    for (int k = 1; k < bins; ++k)
    {
        const double f = k * sampleRate / frame;
        const double lc = std::pow (f / s.lowCutHz, 2.0);
        const double highpass = lc / std::sqrt (1.0 + lc * lc);
        const double lowpass = 1.0 / std::sqrt (1.0 + std::pow (f / s.toneLowpassHz, 2.0));
        tone[(size_t) k] = highpass * lowpass;

        // amplitude factor per second: -60 dB per RT60
        decayRate[(size_t) k] = -3.0 / decayAt (s, f);   // log10 units per second
    }

    std::vector<float> window ((size_t) frame);
    for (int i = 0; i < frame; ++i)
        window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / frame));

    juce::AudioBuffer<float> ir (2, n);
    ir.clear();

    const double width = juce::jlimit (0.0, 1.0, s.stereoWidth);
    juce::Random rngL ((juce::int64) s.seed), rngR ((juce::int64) s.seed * 7919 + 17);
    std::vector<float> specL ((size_t) frame * 2), specR ((size_t) frame * 2);

    const int numFrames = n / hop + 2;

    for (int j = 0; j < numFrames; ++j)
    {
        const int centre = j * hop;
        const int start = centre - frame / 2;
        const double t = (double) centre / sampleRate;

        std::fill (specL.begin(), specL.end(), 0.0f);
        std::fill (specR.begin(), specR.end(), 0.0f);

        for (int k = 1; k < bins; ++k)
        {
            const double amp = tone[(size_t) k] * std::pow (10.0, decayRate[(size_t) k] * t);
            if (amp < 1.0e-9)
                continue;

            const double phiL = rngL.nextDouble() * juce::MathConstants<double>::twoPi;
            const double phiR0 = rngR.nextDouble() * juce::MathConstants<double>::twoPi;
            const double phiR = phiL + width * (phiR0 - phiL);

            specL[(size_t) (2 * k)]     = (float) (amp * std::cos (phiL));
            specL[(size_t) (2 * k + 1)] = (float) (amp * std::sin (phiL));
            specR[(size_t) (2 * k)]     = (float) (amp * std::cos (phiR));
            specR[(size_t) (2 * k + 1)] = (float) (amp * std::sin (phiR));
        }

        fft.performRealOnlyInverseTransform (specL.data());
        fft.performRealOnlyInverseTransform (specR.data());

        for (int i = 0; i < frame; ++i)
        {
            const int idx = start + i;
            if (idx < 0 || idx >= n)
                continue;

            ir.getWritePointer (0)[idx] += specL[(size_t) i] * window[(size_t) i];
            ir.getWritePointer (1)[idx] += specR[(size_t) i] * window[(size_t) i];
        }
    }

    // soft attack and fade to silence at the very end
    const int attack = juce::jmax (1, (int) std::round (s.attackSeconds * sampleRate));
    const int fadeStart = (int) std::round (n * (1.0 - juce::jlimit (0.0, 1.0, s.endFadeFraction)));

    for (int i = 0; i < n; ++i)
    {
        double g = 1.0;

        if (i < attack)
            g *= std::sin (0.5 * juce::MathConstants<double>::pi * (double) i / attack);

        if (i >= fadeStart && n > fadeStart)
            g *= std::cos (0.5 * juce::MathConstants<double>::pi * (double) (i - fadeStart) / (double) (n - fadeStart));

        if (g < 1.0)
        {
            ir.getWritePointer (0)[i] *= (float) g;
            ir.getWritePointer (1)[i] *= (float) g;
        }
    }

    // unit energy (same factor for both sides keeps the stereo balance)
    double energy = 0.0;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* d = ir.getReadPointer (ch);
        for (int i = 0; i < n; ++i)
            energy += (double) d[i] * d[i];
    }

    if (energy > 0.0)
        ir.applyGain ((float) (1.0 / std::sqrt (energy * 0.5)));

    return ir;
}

} // namespace vibe
