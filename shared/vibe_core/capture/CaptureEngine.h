#pragma once

namespace vibe
{

/** Records "the next thing you play" while INPUT is open.

    The audio thread pushes every block into process(). As soon as the signal goes above
    a threshold, a take starts (with a short pre-roll so soft consonants are kept). The take
    ends after a short silence, when the host transport stops, when INPUT is closed, or after
    the maximum length (10 s). Finished takes are handed to another thread through a
    lock-free triple buffer, so the audio thread never waits and never allocates.
*/
class CaptureEngine
{
public:
    struct Settings
    {
        float  startThresholdDb     = -42.0f;  ///< a take starts when a sample is louder than this
        float  silenceThresholdDb   = -50.0f;  ///< below this counts as silence
        double silenceToStopSeconds = 0.9;     ///< this much silence ends the take
        double preRollSeconds       = 0.08;    ///< audio kept from before the start threshold
        double tailSeconds          = 0.08;    ///< audio kept after the last loud sample
        double minSoundSeconds      = 0.05;    ///< shorter blips are ignored
        double maxSeconds           = 10.0;    ///< maximum take length
    };

    CaptureEngine();
    explicit CaptureEngine (const Settings&);

    /** Allocates all buffers. Call from prepareToPlay(), never concurrently with process(). */
    void prepare (double sampleRate);

    void setInputOpen (bool shouldBeOpen) noexcept   { inputOpen.store (shouldBeOpen); }
    bool isInputOpen() const noexcept                { return inputOpen.load(); }

    /** Audio thread. hostIsPlaying: 1 = playing, 0 = stopped, -1 = unknown. */
    void process (const float* const* channels, int numChannels, int numSamples, int hostIsPlaying) noexcept;

    bool   isRecording() const noexcept             { return recording.load(); }
    double getRecordingSeconds() const noexcept     { return recordedSamples.load() / juce::jmax (1.0, sampleRate.load()); }
    double getMaxSeconds() const noexcept           { return settings.maxSeconds; }

    /** Returns the newest finished take since the last call, or nullptr.
        Call from one non-audio thread only (it allocates the returned take). */
    std::shared_ptr<Take> popFinishedTake();

private:
    struct Slot
    {
        juce::AudioBuffer<float> buffer;
        int numSamples = 0;
        double sampleRate = 0.0;
    };

    void beginTake() noexcept;
    void finishTake (bool waitForPauseBeforeNextTake) noexcept;

    Settings settings;

    Slot slots[3];
    int writeIndex = 0;                       // owned by the audio thread
    int readIndex  = 1;                       // owned by the consumer
    std::atomic<int> middle { 2 };            // shared: index | freshFlag
    static constexpr int freshFlag = 4;

    juce::AudioBuffer<float> preRoll;
    int preRollPos = 0, preRollFilled = 0;

    enum class State { idle, recording };
    State state = State::idle;
    int recPos = 0, firstLoud = 0, lastLoud = 0;
    int silentRun = 0;
    bool waitForSilence = false;
    int lastPlaying = -1;

    int maxSamples = 0, preRollSamples = 1, silenceToStop = 1, tailSamples = 0, minSoundSamples = 0;
    float startThreshold = 0.0f, silenceThreshold = 0.0f;

    std::atomic<bool> inputOpen { true }, recording { false };
    std::atomic<int> recordedSamples { 0 };
    std::atomic<double> sampleRate { 44100.0 };

    juce::CriticalSection prepareLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CaptureEngine)
};

} // namespace vibe
