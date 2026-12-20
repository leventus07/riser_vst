namespace vibe
{

void PreviewPlayer::setBuffer (Source source, std::unique_ptr<juce::AudioBuffer<float>> buffer, double sampleRate)
{
    jassert (source != Source::none);

    {
        const juce::SpinLock::ScopedLockType sl (lock);
        auto& e = entries[(int) source];
        std::swap (e.buffer, buffer);
        e.sampleRate = sampleRate;
    }

    // the old buffer (now in `buffer`) is freed here, outside the lock and off the audio thread
}

void PreviewPlayer::play (Source source) noexcept
{
    requestedSource.store ((int) source);
    requestCounter.fetch_add (1);
}

void PreviewPlayer::stop() noexcept
{
    requestedSource.store (0);
    requestCounter.fetch_add (1);
}

void PreviewPlayer::process (juce::AudioBuffer<float>& output, int numSamples) noexcept
{
    const double sr = hostRate.load();
    const float fadeStep = (float) (1.0 / juce::jmax (1.0, 0.008 * sr));   // ~8 ms fades

    const int request = requestCounter.load();
    if (request != lastRequest)
    {
        lastRequest = request;
        const int wanted = requestedSource.load();

        if (wanted == 0)
        {
            stopping = current != 0;
        }
        else
        {
            current = wanted;
            pos = 0.0;
            gain = 0.0f;
            gainTarget = 1.0f;
            stopping = false;
        }
    }

    if (current == 0)
    {
        playingSource.store (0);
        return;
    }

    const juce::SpinLock::ScopedTryLockType tl (lock);
    if (! tl.isLocked())
        return;

    const auto& e = entries[current];
    if (e.buffer == nullptr || e.buffer->getNumSamples() < 2 || e.sampleRate <= 0.0)
    {
        current = 0;
        playingSource.store (0);
        return;
    }

    const auto& src = *e.buffer;
    const int len = src.getNumSamples();
    const int srcCh = src.getNumChannels();
    const int outCh = output.getNumChannels();
    const double step = e.sampleRate / sr;

    for (int i = 0; i < numSamples; ++i)
    {
        if (stopping)
        {
            gain -= fadeStep;
            if (gain <= 0.0f)
            {
                gain = 0.0f;
                current = 0;
                stopping = false;
                break;
            }
        }
        else if (gain < gainTarget)
        {
            gain = juce::jmin (gainTarget, gain + fadeStep);
        }

        const int i0 = (int) pos;
        if (i0 >= len - 1)
        {
            current = 0;
            break;
        }

        const float frac = (float) (pos - i0);

        for (int ch = 0; ch < outCh; ++ch)
        {
            const float* d = src.getReadPointer (juce::jmin (ch, srcCh - 1));
            float v = d[i0] + frac * (d[i0 + 1] - d[i0]);

            if (outCh == 1 && srcCh > 1)
            {
                const float* d2 = src.getReadPointer (1);
                v = 0.5f * (v + d2[i0] + frac * (d2[i0 + 1] - d2[i0]));
            }

            output.getWritePointer (ch)[i] += v * gain;
        }

        pos += step;
    }

    playingSource.store (current);
    position01.store (current != 0 ? pos / (double) len : 0.0);
}

} // namespace vibe
