namespace vibe
{

void OfflineConvolver::prepare (const juce::AudioBuffer<float>& impulse, int maxInputLength)
{
    irLength = impulse.getNumSamples();
    const int needed = juce::jmax (2, maxInputLength + irLength - 1);
    const int order = juce::jmax (1, (int) std::ceil (std::log2 ((double) needed)));

    fft = std::make_unique<juce::dsp::FFT> (order);
    fftSize = fft->getSize();

    irSpectra.assign ((size_t) impulse.getNumChannels(), {});

    for (int ch = 0; ch < impulse.getNumChannels(); ++ch)
    {
        auto& spec = irSpectra[(size_t) ch];
        spec.assign ((size_t) fftSize * 2, 0.0f);
        std::copy (impulse.getReadPointer (ch), impulse.getReadPointer (ch) + irLength, spec.begin());
        fft->performRealOnlyForwardTransform (spec.data(), true);
    }
}

bool OfflineConvolver::process (const float* input, int inputLength, juce::AudioBuffer<float>& output,
                                const std::function<bool()>& shouldAbort) const
{
    jassert (isPreparedFor (inputLength));

    const int numChannels = (int) irSpectra.size();
    const int outLength = inputLength + irLength - 1;
    output.setSize (numChannels, outLength, false, false, true);

    std::vector<float> x ((size_t) fftSize * 2, 0.0f);
    std::copy (input, input + inputLength, x.begin());
    fft->performRealOnlyForwardTransform (x.data(), true);

    std::vector<float> y ((size_t) fftSize * 2, 0.0f);
    const int numBins = fftSize / 2 + 1;

    for (int ch = 0; ch < numChannels; ++ch)
    {
        if (shouldAbort && shouldAbort())
            return false;

        const auto& h = irSpectra[(size_t) ch];

        for (int k = 0; k < numBins; ++k)
        {
            const float xr = x[(size_t) (2 * k)], xi = x[(size_t) (2 * k + 1)];
            const float hr = h[(size_t) (2 * k)], hi = h[(size_t) (2 * k + 1)];
            y[(size_t) (2 * k)]     = xr * hr - xi * hi;
            y[(size_t) (2 * k + 1)] = xr * hi + xi * hr;
        }

        std::fill (y.begin() + 2 * numBins, y.end(), 0.0f);
        fft->performRealOnlyInverseTransform (y.data());
        output.copyFrom (ch, 0, y.data(), outLength);
    }

    return true;
}

void OfflineConvolver::convolveDirect (const float* x, int n, const float* h, int m, float* out)
{
    std::fill (out, out + n + m - 1, 0.0f);

    for (int i = 0; i < n; ++i)
        for (int j = 0; j < m; ++j)
            out[i + j] += x[i] * h[j];
}

} // namespace vibe
