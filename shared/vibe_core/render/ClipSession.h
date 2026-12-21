#pragma once

namespace vibe
{

/** What a plugin's renderer gets: the take, the chosen part of it and the host tempo. */
struct RenderInput
{
    TakePtr take;
    Selection selection;
    double bpm = 120.0;
};

/** What a plugin's renderer returns: the finished clip. */
struct RenderOutput
{
    juce::AudioBuffer<float> audio;   ///< stereo clip, its END belongs on the start of the word
    double sampleRate = 0.0;
    juce::String fileDescription;     ///< part of the exported file name, e.g. "Classic 2.3s"
    int revision = 0;                 ///< set by the session
};

/** The shared heart of every clip generator plugin:

    Capture (audio thread) -> Take -> Selection -> background render -> preview + WAV export.

    The plugin supplies only a render function. Everything that is the same for all
    plugins (recording, threads, preview, export, saving the take in the project) lives here.
*/
class ClipSession : private juce::Thread
{
public:
    using AbortCheck = std::function<bool()>;
    using RenderFunction = std::function<std::unique_ptr<RenderOutput> (const RenderInput&, const AbortCheck&)>;

    ClipSession (juce::String pluginName, RenderFunction renderFunction,
                 const CaptureEngine::Settings& captureSettings = {});
    ~ClipSession() override;

    //==============================================================================
    // Audio side
    void prepare (double sampleRate);

    /** Call at the start of processBlock with the untouched input.
        Records the input, reads the tempo and mixes the LISTEN preview into the buffer. */
    void processBlock (juce::AudioBuffer<float>& buffer, int numInputChannels, juce::AudioPlayHead* playHead) noexcept;

    CaptureEngine& getCapture() noexcept   { return capture; }
    PreviewPlayer& getPreview() noexcept   { return preview; }

    /** Lock-free, callable from any thread (also the audio thread): render again soon. */
    void requestRender() noexcept           { renderRequested.store (true); }

    //==============================================================================
    // Message thread side
    void setTake (std::shared_ptr<Take> newTake, const Selection* selectionToUse = nullptr);
    bool loadAudioFile (const juce::File& file, juce::String& errorMessage);
    void clearTake();

    TakePtr   getTake() const;
    Selection getSelection() const;
    void      setSelection (Selection newSelection);
    void      resetSelection();
    void      getSnapPoints (std::vector<double>& starts, std::vector<double>& ends) const;

    std::shared_ptr<const RenderOutput> getResult() const;

    int  getTakeRevision() const noexcept       { return takeRevision.load(); }
    int  getSelectionRevision() const noexcept  { return selectionRevision.load(); }
    int  getResultRevision() const noexcept     { return resultRevision.load(); }
    bool isRendering() const noexcept           { return rendering.load() || renderRequested.load(); }
    double getBpm() const noexcept              { return bpm.load(); }
    bool hasHostTempo() const noexcept          { return hostTempoKnown.load(); }
    double getHostSampleRate() const noexcept   { return hostSampleRate.load(); }

    /** Writes the current result as WAV (once per result) and returns the file. */
    juce::File exportResult();
    juce::File getRendersFolder() const         { return exporter.getRendersFolder(); }

    /** Plays the clip (FX) or the selected part of the take (RAW). */
    void listen (PreviewPlayer::Source source);

    /** Plays any buffer through the preview (PreviewPlayer::Source::custom), for example the
        clip followed by the word, or a single repeat. Any thread except the audio thread. */
    void playBuffer (std::unique_ptr<juce::AudioBuffer<float>> buffer, double sampleRate);

    //==============================================================================
    // Saving inside the DAW project
    void writeState (juce::ValueTree& tree);
    void readState (const juce::ValueTree& tree);

    /** Blocks until the queued render is done (used by tests and the command line tool). */
    bool waitForRender (int timeoutMs);

private:
    void run() override;
    void doRender();
    void updateRawPreview();

    juce::String pluginName;
    RenderFunction renderFunction;
    CaptureEngine capture;
    PreviewPlayer preview;
    ClipExporter exporter;

    mutable juce::CriticalSection stateLock;
    TakePtr take;
    Selection selection;
    std::vector<double> snapStarts, snapEnds;
    std::shared_ptr<const RenderOutput> result;
    juce::MemoryBlock encodedTake;
    juce::int64 encodedTakeId = -1;

    juce::File exportedFile;
    int exportedRevision = -1;

    std::atomic<bool> renderRequested { false }, rendering { false };
    std::atomic<int> takeRevision { 0 }, selectionRevision { 0 }, resultRevision { 0 };
    std::atomic<double> bpm { 120.0 }, hostSampleRate { 44100.0 };
    std::atomic<bool> hostTempoKnown { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClipSession)
};

} // namespace vibe
