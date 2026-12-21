#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace echo
{

static const juce::Identifier stateType { "EchoState" };
static const juce::Identifier sessionType { "Session" };

static const juce::ParameterID* allParams[] = { &ParamIDs::repeats, &ParamIDs::grid, &ParamIDs::feel,
                                                &ParamIDs::character, &ParamIDs::pingPong, &ParamIDs::curve };

juce::AudioProcessorValueTreeState::ParameterLayout EchoProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterInt> (
        ParamIDs::repeats, "Repeats", minRepeats, maxRepeats, defaultRepeats,
        AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return String (v) + " repeats"; })));

    layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::grid, "Grid", gridChoices, defaultGridIndex));
    layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::feel, "Dotted / Triplet", feelChoices, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::character, "Character", characterChoices, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParamIDs::pingPong, "Ping-Pong", false));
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

EchoProcessor::EchoProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "EchoParams", createParameterLayout()),
      session ("echo",
               [this] (const vibe::RenderInput& in, const vibe::ClipSession::AbortCheck& abort)
               {
                   return renderer.render (in, getParamsSnapshot(), abort);
               })
{
    for (auto* id : allParams)
        parameters.addParameterListener (id->getParamID(), this);
}

EchoProcessor::~EchoProcessor()
{
    for (auto* id : allParams)
        parameters.removeParameterListener (id->getParamID(), this);
}

Params EchoProcessor::getParamsSnapshot() const
{
    auto value = [this] (const juce::ParameterID& id) { return parameters.getRawParameterValue (id.getParamID())->load(); };

    Params p;
    p.repeats = juce::jlimit (minRepeats, maxRepeats, juce::roundToInt (value (ParamIDs::repeats)));
    p.gridDenominator = gridDenominators[juce::jlimit (0, 5, juce::roundToInt (value (ParamIDs::grid)))];
    p.feel = (Feel) juce::jlimit (0, 2, juce::roundToInt (value (ParamIDs::feel)));
    p.character = (Character) juce::jlimit (0, 2, juce::roundToInt (value (ParamIDs::character)));
    p.pingPong = value (ParamIDs::pingPong) > 0.5f;
    p.curve = value (ParamIDs::curve);
    return p;
}

void EchoProcessor::parameterChanged (const juce::String&, float)
{
    session.requestRender();   // lock-free, safe from the audio thread (automation)
}

//==============================================================================
void EchoProcessor::prepareToPlay (double sampleRate, int)
{
    session.prepare (sampleRate);
}

bool EchoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

void EchoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    // The audio passes through untouched. The session records it (INPUT OPEN),
    // follows the host tempo and adds the LISTEN preview on top.
    session.processBlock (buffer, numIn, getPlayHead());
}

//==============================================================================
juce::AudioProcessorEditor* EchoProcessor::createEditor()
{
    return new EchoEditor (*this);
}

void EchoProcessor::getStateInformation (juce::MemoryBlock& destData)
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

void EchoProcessor::setStateInformation (const void* data, int sizeInBytes)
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

} // namespace echo

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new echo::EchoProcessor();
}
