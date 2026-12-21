#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vibe_core/vibe_core.h>
#include "ChoppaRenderer.h"
#include "ChoppaParameters.h"

namespace choppa
{

/** Undo / redo for the sound settings (60 steps), kept while the plugin is open. */
class UndoHistory
{
public:
    static constexpr int maxSteps = 60;

    /** Call regularly (message thread). A change is stored once it has settled. */
    void track (const Settings& current, bool userIsDragging);

    bool canUndo (const Settings& current) const;
    bool canRedo() const noexcept                 { return ! future.empty(); }

    /** Returns the settings to go back / forward to (or nothing). */
    std::optional<Settings> undo (const Settings& current);
    std::optional<Settings> redo (const Settings& current);

    static bool same (const Settings& a, const Settings& b);

private:
    std::vector<Settings> past, future;
    std::optional<Settings> committed;
    int settleTicks = 0;
};

/** RISER - choppa.

    Sits as an effect on the vocal track and passes the audio through unchanged (zero latency).
    While INPUT is open it records the next thing that plays, renders the stutter in the
    background and offers it as a WAV for drag & drop.
*/
class ChoppaProcessor : public juce::AudioProcessor,
                        private juce::AudioProcessorValueTreeState::Listener
{
public:
    ChoppaProcessor();
    ~ChoppaProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                      { return true; }

    const juce::String getName() const override          { return JucePlugin_Name; }
    bool acceptsMidi() const override                    { return false; }
    bool producesMidi() const override                   { return false; }
    bool isMidiEffect() const override                   { return false; }
    double getTailLengthSeconds() const override         { return 0.0; }

    int getNumPrograms() override                        { return 1; }
    int getCurrentProgram() override                     { return 0; }
    void setCurrentProgram (int) override                {}
    const juce::String getProgramName (int) override     { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getParameters() noexcept  { return parameters; }
    vibe::ClipSession& getSession() noexcept                      { return session; }
    UndoHistory& getUndoHistory() noexcept                        { return undoHistory; }

    /** Everything that shapes the sound, including the bars (any thread). */
    Settings getSettings() const;

    /** Sets parameters (with gestures) and, if asked, the bars. Message thread. */
    void applySettings (const Settings& settings, bool includeBars);

    // --- the bars under the display (not automatable) ---------------------------------
    void setRepeatVolume (int index, float volume);
    void setRepeatMuted (int index, bool muted);
    void resetRepeatLevels();
    int  getLevelsRevision() const noexcept     { return levelsRevision.load(); }

    // --- presets ----------------------------------------------------------------------
    void loadFactoryPreset (int index);
    void randomise();
    juce::File getUserPresetFolder() const;
    juce::StringArray getUserPresetNames() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    /** Factory name, the user preset name (if unchanged) or "Custom". */
    juce::String getPresetDisplayName() const;

    static constexpr const char* version = "0.1.0";

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    juce::AudioProcessorValueTreeState parameters;
    Renderer renderer;

    mutable juce::CriticalSection levelsLock;
    std::array<float, maxRepeats> volumes;
    std::array<bool, maxRepeats> mutes {};
    std::atomic<int> levelsRevision { 0 };

    UndoHistory undoHistory;
    juce::String userPresetName;
    std::optional<Settings> userPresetSettings;

    vibe::ClipSession session;   // keep last: its render thread uses the members above

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoppaProcessor)
};

} // namespace choppa
