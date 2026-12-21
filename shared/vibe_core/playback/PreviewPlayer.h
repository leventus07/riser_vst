#pragma once

namespace vibe
{

/** LISTEN: plays the rendered clip (FX) or the selected part of the take (RAW) inside the
    plugin, mixed on top of the plugin's output. `custom` plays any other buffer a plugin
    puts there (e.g. the clip followed by the word).

    Buffers are swapped in from other threads under a SpinLock; the audio thread only ever
    try-locks and never owns or frees a buffer, so it never blocks or deallocates.
*/
class PreviewPlayer
{
public:
    enum class Source { none = 0, fx = 1, raw = 2, custom = 3 };

    void prepare (double hostSampleRate) noexcept { hostRate.store (hostSampleRate > 0.0 ? hostSampleRate : 44100.0); }

    /** Any non-audio thread. Replaces the audio for a source (nullptr clears it). */
    void setBuffer (Source source, std::unique_ptr<juce::AudioBuffer<float>> buffer, double sampleRate);

    void play (Source source) noexcept;
    void stop() noexcept;

    Source getPlayingSource() const noexcept    { return (Source) playingSource.load(); }
    bool   isPlaying() const noexcept           { return playingSource.load() != 0; }
    /** 0..1 inside the playing buffer. */
    double getPosition() const noexcept         { return position01.load(); }

    /** Audio thread: adds the preview to the output buffer. */
    void process (juce::AudioBuffer<float>& output, int numSamples) noexcept;

private:
    struct Entry
    {
        std::unique_ptr<juce::AudioBuffer<float>> buffer;
        double sampleRate = 0.0;
    };

    Entry entries[4];
    juce::SpinLock lock;

    std::atomic<int> requestedSource { 0 };
    std::atomic<int> requestCounter { 0 };
    std::atomic<int> playingSource { 0 };
    std::atomic<double> position01 { 0.0 };
    std::atomic<double> hostRate { 44100.0 };

    // audio thread only
    int lastRequest = 0;
    int current = 0;
    double pos = 0.0;
    float gain = 0.0f, gainTarget = 1.0f;
    bool stopping = false;
};

} // namespace vibe
