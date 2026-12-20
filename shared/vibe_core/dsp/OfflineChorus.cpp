namespace vibe
{

void OfflineChorus::process (juce::AudioBuffer<float>& buffer, double sampleRate, const Settings& s)
{
    const int numCh = buffer.getNumChannels();
    const int inLen = buffer.getNumSamples();
    if (inLen <= 0 || numCh <= 0 || sampleRate <= 0.0)
        return;

    const int voices = juce::jmax (1, s.voices);
    const double maxDelayMs = s.baseDelayMs + s.delaySpreadMs * (voices - 1) + s.depthMs;
    const int extra = s.extendTail ? (int) std::ceil (maxDelayMs * 0.001 * sampleRate) + 2 : 0;
    const int outLen = inLen + extra;

    juce::AudioBuffer<float> out (numCh, outLen);
    out.clear();

    const double twoPi = juce::MathConstants<double>::twoPi;
    const double rateSpread[] = { 1.0, 1.37, 0.71, 1.83, 0.53 };

    for (int ch = 0; ch < numCh; ++ch)
    {
        const float* in = buffer.getReadPointer (ch);
        float* o = out.getWritePointer (ch);

        for (int i = 0; i < inLen; ++i)
            o[i] = (float) (s.dryGain * in[i]);

        for (int v = 0; v < voices; ++v)
        {
            const double rate = s.rateHz * rateSpread[v % 5];
            // left and right voices run with opposite / shifted LFO phases -> width
            const double phase = (v * 2.1) + (ch == 0 ? 0.0 : juce::MathConstants<double>::pi * 0.77);
            const double base = (s.baseDelayMs + s.delaySpreadMs * v) * 0.001 * sampleRate;
            const double depth = s.depthMs * 0.001 * sampleRate;
            const double gain = s.wetGain / voices;

            for (int i = 0; i < outLen; ++i)
            {
                const double delay = base + depth * std::sin (twoPi * rate * i / sampleRate + phase);
                const double pos = i - delay;
                if (pos < 0.0)
                    continue;

                const int i0 = (int) pos;
                if (i0 >= inLen)
                    continue;

                const double frac = pos - i0;
                const float a = in[i0];
                const float b = i0 + 1 < inLen ? in[i0 + 1] : 0.0f;
                o[i] += (float) (gain * (a + frac * (b - a)));
            }
        }
    }

    buffer = std::move (out);
}

} // namespace vibe
