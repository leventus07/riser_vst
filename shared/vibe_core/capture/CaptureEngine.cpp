namespace vibe
{

CaptureEngine::CaptureEngine() : CaptureEngine (Settings{}) {}

CaptureEngine::CaptureEngine (const Settings& s) : settings (s)
{
    prepare (44100.0);
}

void CaptureEngine::prepare (double newSampleRate)
{
    const juce::ScopedLock sl (prepareLock);

    newSampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    sampleRate.store (newSampleRate);

    maxSamples      = juce::jmax (1, (int) std::ceil (settings.maxSeconds * newSampleRate));
    preRollSamples  = juce::jmax (1, (int) std::ceil (settings.preRollSeconds * newSampleRate));
    silenceToStop   = juce::jmax (1, (int) std::ceil (settings.silenceToStopSeconds * newSampleRate));
    tailSamples     = juce::jmax (0, (int) std::ceil (settings.tailSeconds * newSampleRate));
    minSoundSamples = juce::jmax (0, (int) std::ceil (settings.minSoundSeconds * newSampleRate));

    startThreshold   = juce::Decibels::decibelsToGain (settings.startThresholdDb);
    silenceThreshold = juce::Decibels::decibelsToGain (settings.silenceThresholdDb);

    for (auto& slot : slots)
    {
        slot.buffer.setSize (2, maxSamples, true, true, false);
        slot.numSamples = juce::jmin (slot.numSamples, maxSamples);
    }

    preRoll.setSize (2, preRollSamples, false, true, false);
    preRoll.clear();
    preRollPos = preRollFilled = 0;

    state = State::idle;
    recPos = firstLoud = lastLoud = silentRun = 0;
    waitForSilence = false;
    lastPlaying = -1;
    recording.store (false);
    recordedSamples.store (0);
}

void CaptureEngine::process (const float* const* channels, int numChannels, int numSamples, int hostIsPlaying) noexcept
{
    if (! inputOpen.load())
    {
        if (state == State::recording)
            finishTake (false);

        return;
    }

    if (numChannels <= 0 || channels == nullptr)
        return;

    // Stopping the transport ends the take.
    if (hostIsPlaying >= 0)
    {
        if (state == State::recording && lastPlaying == 1 && hostIsPlaying == 0)
            finishTake (true);   // what still sounds after the stop is not a new take

        lastPlaying = hostIsPlaying;
    }

    const float* left  = channels[0];
    const float* right = numChannels > 1 ? channels[1] : channels[0];

    for (int i = 0; i < numSamples; ++i)
    {
        const float l = left[i], r = right[i];
        const float peak = juce::jmax (std::abs (l), std::abs (r));

        if (state == State::idle)
        {
            // After a take hit the 10 s limit, wait for a pause before starting the next one,
            // so one long phrase is not chopped into several takes.
            if (waitForSilence)
            {
                silentRun = peak < silenceThreshold ? silentRun + 1 : 0;

                if (silentRun >= silenceToStop)
                    waitForSilence = false;
            }

            if (! waitForSilence && peak >= startThreshold)
            {
                beginTake();
            }
            else
            {
                preRoll.setSample (0, preRollPos, l);
                preRoll.setSample (1, preRollPos, r);
                preRollPos = (preRollPos + 1) % preRollSamples;
                preRollFilled = juce::jmin (preRollFilled + 1, preRollSamples);
                continue;
            }
        }

        // recording
        auto& slot = slots[writeIndex];
        slot.buffer.setSample (0, recPos, l);
        slot.buffer.setSample (1, recPos, r);

        if (peak >= silenceThreshold)
            lastLoud = recPos;

        ++recPos;

        if (recPos >= maxSamples)
            finishTake (true);
        else if (recPos - 1 - lastLoud >= silenceToStop)
            finishTake (false);
    }

    recordedSamples.store (state == State::recording ? recPos : 0);
}

void CaptureEngine::beginTake() noexcept
{
    auto& slot = slots[writeIndex];
    slot.sampleRate = sampleRate.load();

    // Copy the pre-roll in chronological order.
    const int n = juce::jmin (preRollFilled, maxSamples - 1);
    const int first = (preRollPos - n + preRollSamples) % preRollSamples;

    for (int k = 0; k < n; ++k)
    {
        const int src = (first + k) % preRollSamples;
        slot.buffer.setSample (0, k, preRoll.getSample (0, src));
        slot.buffer.setSample (1, k, preRoll.getSample (1, src));
    }

    recPos = n;
    firstLoud = lastLoud = n;
    preRollPos = preRollFilled = 0;
    silentRun = 0;
    state = State::recording;
    recording.store (true);
}

void CaptureEngine::finishTake (bool waitForPauseBeforeNextTake) noexcept
{
    state = State::idle;
    recording.store (false);
    recordedSamples.store (0);
    waitForSilence = waitForPauseBeforeNextTake;
    silentRun = 0;

    auto& slot = slots[writeIndex];
    const int end = juce::jmin (recPos, lastLoud + 1 + tailSamples);
    const bool longEnough = (lastLoud - firstLoud) >= minSoundSamples;

    if (! longEnough || end <= 0)
        return;

    // Short fade-out so the take never ends with a click.
    const int fade = juce::jmin (end, juce::jmax (1, (int) (0.005 * slot.sampleRate)));
    for (int ch = 0; ch < 2; ++ch)
        slot.buffer.applyGainRamp (ch, end - fade, fade, 1.0f, 0.0f);

    slot.numSamples = end;

    const int old = middle.exchange (writeIndex | freshFlag);
    writeIndex = old & 3;
}

std::shared_ptr<Take> CaptureEngine::popFinishedTake()
{
    const juce::ScopedLock sl (prepareLock);

    if ((middle.load() & freshFlag) == 0)
        return nullptr;

    const int old = middle.exchange (readIndex);
    readIndex = old & 3;

    const auto& slot = slots[readIndex];
    return Take::fromBuffer (slot.buffer, slot.numSamples, slot.sampleRate);
}

} // namespace vibe
