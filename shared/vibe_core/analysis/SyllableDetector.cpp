namespace vibe
{

std::vector<juce::Range<int>> SyllableDetector::detect (const juce::AudioBuffer<float>& audio, double sampleRate,
                                                        const Settings& s)
{
    std::vector<juce::Range<int>> result;

    const int total = audio.getNumSamples();
    if (total <= 0 || sampleRate <= 0.0 || audio.getNumChannels() <= 0)
        return result;

    const int block = juce::jmax (1, (int) std::round (s.blockSeconds * sampleRate));
    const int numBlocks = (total + block - 1) / block;

    std::vector<float> rms ((size_t) numBlocks, 0.0f);
    float maxRms = 0.0f;

    for (int b = 0; b < numBlocks; ++b)
    {
        const int start = b * block;
        const int len = juce::jmin (block, total - start);
        double sum = 0.0;

        for (int ch = 0; ch < audio.getNumChannels(); ++ch)
        {
            const float* d = audio.getReadPointer (ch, start);
            for (int i = 0; i < len; ++i)
                sum += (double) d[i] * d[i];
        }

        rms[(size_t) b] = (float) std::sqrt (sum / (double) (len * audio.getNumChannels()));
        maxRms = juce::jmax (maxRms, rms[(size_t) b]);
    }

    if (maxRms <= 1.0e-6f)
        return result;

    const float threshold = (float) (s.relThreshold * maxRms);

    // 1. raw islands in blocks
    std::vector<juce::Range<int>> islands;
    int runStart = -1;

    for (int b = 0; b <= numBlocks; ++b)
    {
        const bool on = b < numBlocks && rms[(size_t) b] >= threshold;

        if (on && runStart < 0)
            runStart = b;
        else if (! on && runStart >= 0)
        {
            islands.push_back ({ runStart, b });
            runStart = -1;
        }
    }

    // 2. merge short gaps
    const int mergeBlocks = (int) std::round (s.mergeGapSeconds * sampleRate / block);
    std::vector<juce::Range<int>> merged;

    for (const auto& r : islands)
    {
        if (! merged.empty() && r.getStart() - merged.back().getEnd() < mergeBlocks)
            merged.back().setEnd (r.getEnd());
        else
            merged.push_back (r);
    }

    // 3. drop short islands, convert to samples, pad
    const int minLen = (int) std::round (s.minLenSeconds * sampleRate);
    const int pad = (int) std::round (s.padSeconds * sampleRate);

    for (const auto& r : merged)
    {
        const int a = r.getStart() * block;
        const int e = juce::jmin (total, r.getEnd() * block);

        if (e - a < minLen)
            continue;

        result.push_back ({ juce::jmax (0, a - pad), juce::jmin (total, e + pad) });
    }

    return result;
}

namespace
{
    /** Loudest 5 ms block (RMS over all channels) inside [start, end). */
    float loudestBlock (const juce::AudioBuffer<float>& audio, int start, int end, int block)
    {
        float best = 0.0f;
        const int numCh = audio.getNumChannels();

        for (int b = start; b < end; b += block)
        {
            const int len = juce::jmin (block, end - b);
            double sum = 0.0;

            for (int ch = 0; ch < numCh; ++ch)
            {
                const float* d = audio.getReadPointer (ch, b);
                for (int i = 0; i < len; ++i)
                    sum += (double) d[i] * d[i];
            }

            best = juce::jmax (best, (float) std::sqrt (sum / (double) juce::jmax (1, len * numCh)));
        }

        return best;
    }
}

Selection SyllableDetector::defaultSelection (const Take& take)
{
    const auto segments = detect (take.audio, take.sampleRate);
    const int total = take.getNumSamples();

    if (segments.empty() || total <= 0)
        return {};

    const int block = juce::jmax (1, (int) std::round (0.005 * take.sampleRate));
    const float takePeak = loudestBlock (take.audio, 0, total, block);

    // First island that is long enough and loud enough to be a real syllable
    // (not a click, a breath or the quiet tail of something before the word) ...
    const int minLen = (int) (0.08 * take.sampleRate);
    const float minPeak = takePeak * 0.25f; // -12 dB below the loudest moment
    auto chosen = segments.front();
    float chosenPeak = -1.0f;

    for (const auto& s : segments)
    {
        const float peak = loudestBlock (take.audio, s.getStart(), s.getEnd(), block);

        if (s.getLength() >= minLen && peak >= minPeak)
        {
            chosen = s;
            break;
        }

        if (peak > chosenPeak) // fallback: the loudest island
        {
            chosen = s;
            chosenPeak = peak;
        }
    }

    // ... but never more than 0.6 s: on dense material (a full mix, legato singing)
    // the "syllable" can be very long, and a short piece makes a cleaner riser.
    const int maxLen = (int) (0.6 * take.sampleRate);
    if (chosen.getLength() > maxLen)
        chosen.setLength (maxLen);

    return { chosen.getStart() / (double) total, chosen.getEnd() / (double) total };
}

void SyllableDetector::snapPoints (const Take& take, std::vector<double>& starts, std::vector<double>& ends)
{
    starts.clear();
    ends.clear();

    const int total = take.getNumSamples();
    if (total <= 0)
        return;

    for (const auto& r : detect (take.audio, take.sampleRate))
    {
        starts.push_back (r.getStart() / (double) total);
        ends.push_back (r.getEnd() / (double) total);
    }
}

} // namespace vibe
