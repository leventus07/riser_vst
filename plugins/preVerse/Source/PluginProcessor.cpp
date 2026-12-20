#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace preverse
{

static const juce::Identifier stateType { "PreVerseState" };
static const juce::Identifier sessionType { "Session" };

juce::AudioProcessorValueTreeState::ParameterLayout PreVerseProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (
        ParamIDs::length, "Reverse Length", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        AudioParameterFloatAttributes()
            .withLabel ("%")
            .withStringFromValueFunction ([] (float v, int)
            {
                return String (roundToInt (v)) + " % (" + String (lengthSecondsForPercent (v), 1) + " s)";
            })));

    layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::character, "Character", characterChoices, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParamIDs::tremolo, "Tremolo", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::tremoloRate, "Tremolo Rate", tremoloRateChoices, 0));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParamIDs::curve, "Build-up Curve", NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int)
            {
                if (std::abs (v) < 0.02f) return String ("Natural");
                return String (v > 0.0f ? "Later " : "Earlier ") + String (roundToInt (std::abs (v) * 100.0f)) + " %";
            })));

    return layout;
}

PreVerseProcessor::PreVerseProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PreVerseParams", createParameterLayout()),
      session ("preVerse",
               [this] (const vibe::RenderInput& in, const vibe::ClipSession::AbortCheck& abort)
               {
                   return renderer.render (in, getParamsSnapshot(), abort);
               })
{
    for (auto* id : { &ParamIDs::length, &ParamIDs::character, &ParamIDs::tremolo,
                      &ParamIDs::tremoloRate, &ParamIDs::curve })
        parameters.addParameterListener (id->getParamID(), this);
}

PreVerseProcessor::~PreVerseProcessor()
{
    for (auto* id : { &ParamIDs::length, &ParamIDs::character, &ParamIDs::tremolo,
                      &ParamIDs::tremoloRate, &ParamIDs::curve })
        parameters.removeParameterListener (id->getParamID(), this);
}

Params PreVerseProcessor::getParamsSnapshot() const
{
    Params p;
    p.lengthPercent = parameters.getRawParameterValue (ParamIDs::length.getParamID())->load();
    p.character = (Character) juce::jlimit (0, 2, juce::roundToInt (parameters.getRawParameterValue (ParamIDs::character.getParamID())->load()));
    p.tremolo = parameters.getRawParameterValue (ParamIDs::tremolo.getParamID())->load() > 0.5f;
    const int rate = juce::jlimit (0, 3, juce::roundToInt (parameters.getRawParameterValue (ParamIDs::tremoloRate.getParamID())->load()));
    p.tremoloDenominator = tremoloDenominators[rate];
    p.curve = parameters.getRawParameterValue (ParamIDs::curve.getParamID())->load();
    return p;
}

void PreVerseProcessor::parameterChanged (const juce::String&, float)
{
    session.requestRender();   // lock-free, safe from the audio thread (automation)
}

//==============================================================================
void PreVerseProcessor::prepareToPlay (double sampleRate, int)
{
    session.prepare (sampleRate);
}

bool PreVerseProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

void PreVerseProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    // The audio passes through untouched. The session records it (INPUT OPEN)
    // and adds the LISTEN preview on top.
    session.processBlock (buffer, numIn, getPlayHead());
}

//==============================================================================
juce::AudioProcessorEditor* PreVerseProcessor::createEditor()
{
    return new PreVerseEditor (*this);
}

void PreVerseProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root (stateType);
    root.setProperty ("version", 1, nullptr);
    root.appendChild (parameters.copyState(), nullptr);

    juce::ValueTree sessionTree (sessionType);
    session.writeState (sessionTree);
    root.appendChild (sessionTree, nullptr);

    juce::MemoryOutputStream stream (destData, false);
    root.writeToStream (stream);
}

void PreVerseProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto root = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);
    if (! root.hasType (stateType))
        return;

    const auto params = root.getChildWithName (parameters.state.getType());
    if (params.isValid())
        parameters.replaceState (params);

    session.readState (root.getChildWithName (sessionType));
    session.requestRender();
}

} // namespace preverse

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new preverse::PreVerseProcessor();
}
