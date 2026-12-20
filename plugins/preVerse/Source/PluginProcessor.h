#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vibe_core/vibe_core.h>
#include "PreVerseRenderer.h"

namespace preverse
{

namespace ParamIDs
{
    inline const juce::ParameterID length      { "length", 1 };
    inline const juce::ParameterID character   { "character", 1 };
    inline const juce::ParameterID tremolo     { "tremolo", 1 };
    inline const juce::ParameterID tremoloRate { "tremoloRate", 1 };
    inline const juce::ParameterID curve       { "curve", 1 };
}

inline const juce::StringArray characterChoices { "Classic", "Phone", "Chorus" };
inline const juce::StringArray tremoloRateChoices { "1/8", "1/16", "1/32", "1/64" };
inline constexpr int tremoloDenominators[] = { 8, 16, 32, 64 };

/** RISER - preVerse.

    Sits as an effect on the vocal track and passes the audio through unchanged
    (zero latency). While INPUT is open it records the next thing that plays, renders the
    reverse reverb riser in the background and offers it as a WAV for drag & drop.
*/
class PreVerseProcessor : public juce::AudioProcessor,
                          private juce::AudioProcessorValueTreeState::Listener
{
public:
    PreVerseProcessor();
    ~PreVerseProcessor() override;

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
    Params getParamsSnapshot() const;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    juce::AudioProcessorValueTreeState parameters;
    Renderer renderer;
    vibe::ClipSession session;   // keep last: its render thread uses the members above

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PreVerseProcessor)
};

} // namespace preverse
