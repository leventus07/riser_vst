#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace choppa
{

static const juce::Identifier stateType { "ChoppaState" };
static const juce::Identifier sessionType { "Session" };
static const juce::Identifier levelsType { "Levels" };
static const juce::Identifier presetType { "ChoppaPreset" };

//==============================================================================
bool UndoHistory::same (const Settings& a, const Settings& b)
{
    for (const auto& spec : Parameters::all())
        if (std::abs (spec.get (a) - spec.get (b)) > 1.0e-4f)
            return false;

    return a.volume == b.volume && a.mute == b.mute;
}

void UndoHistory::track (const Settings& current, bool userIsDragging)
{
    if (! committed.has_value())
    {
        committed = current;
        return;
    }

    if (same (current, *committed))
    {
        settleTicks = 0;
        return;
    }

    // store a change once the mouse is up and nothing moved for a moment
    if (userIsDragging || ++settleTicks < 8)
        return;

    past.push_back (*committed);
    if ((int) past.size() > maxSteps)
        past.erase (past.begin());

    future.clear();
    committed = current;
    settleTicks = 0;
}

bool UndoHistory::canUndo (const Settings& current) const
{
    return ! past.empty() || (committed.has_value() && ! same (current, *committed));
}

bool UndoHistory::canRedo (const Settings& current) const
{
    // a new change since the undo ends the redo chain (see redo())
    return ! future.empty() && (! committed.has_value() || same (current, *committed));
}

std::optional<Settings> UndoHistory::undo (const Settings& current)
{
    if (committed.has_value() && ! same (current, *committed))
    {
        // a change that has not settled yet: store it first, like track() would,
        // so the redo steps of an older branch can no longer come back
        past.push_back (*committed);
        if ((int) past.size() > maxSteps)
            past.erase (past.begin());

        future.clear();
        committed = current;
    }

    if (past.empty() || ! committed.has_value())
        return std::nullopt;

    future.push_back (*committed);
    committed = past.back();
    past.pop_back();
    settleTicks = 0;
    return committed;
}

std::optional<Settings> UndoHistory::redo (const Settings& current)
{
    if (future.empty())
        return std::nullopt;

    if (committed.has_value() && ! same (current, *committed))
        return std::nullopt;   // something new happened since the undo: no redo

    past.push_back (current);
    committed = future.back();
    future.pop_back();
    settleTicks = 0;
    return committed;
}

//==============================================================================
ChoppaProcessor::ChoppaProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "ChoppaParams", Parameters::createLayout()),
      session ("choppa",
               [this] (const vibe::RenderInput& in, const vibe::ClipSession::AbortCheck& abort)
               {
                   return renderer.render (in, getSettings(), abort);
               })
{
    volumes.fill (1.0f);

    for (const auto& spec : Parameters::all())
        parameters.addParameterListener (spec.id, this);
}

ChoppaProcessor::~ChoppaProcessor()
{
    for (const auto& spec : Parameters::all())
        parameters.removeParameterListener (spec.id, this);
}

Settings ChoppaProcessor::getSettings() const
{
    Settings s;
    Parameters::read (parameters, s);

    const juce::ScopedLock sl (levelsLock);
    s.volume = volumes;
    s.mute = mutes;
    return s;
}

void ChoppaProcessor::applySettings (const Settings& settings, bool includeBars)
{
    Parameters::write (parameters, settings);

    if (includeBars)
    {
        {
            const juce::ScopedLock sl (levelsLock);
            volumes = settings.volume;
            mutes = settings.mute;
        }

        ++levelsRevision;
        session.requestRender();
    }
}

void ChoppaProcessor::parameterChanged (const juce::String&, float)
{
    session.requestRender();   // lock-free, safe from the audio thread (automation)
}

//==============================================================================
void ChoppaProcessor::setRepeatVolume (int index, float volume)
{
    if (index < 0 || index >= maxRepeats)
        return;

    {
        const juce::ScopedLock sl (levelsLock);
        volumes[(size_t) index] = juce::jlimit (0.0f, 1.0f, volume);
    }

    ++levelsRevision;
    session.requestRender();
}

void ChoppaProcessor::setRepeatMuted (int index, bool muted)
{
    if (index < 0 || index >= maxRepeats)
        return;

    {
        const juce::ScopedLock sl (levelsLock);
        mutes[(size_t) index] = muted;
    }

    ++levelsRevision;
    session.requestRender();
}

void ChoppaProcessor::resetRepeatLevels()
{
    {
        const juce::ScopedLock sl (levelsLock);
        volumes.fill (1.0f);
        mutes.fill (false);
    }

    ++levelsRevision;
    session.requestRender();
}

//==============================================================================
void ChoppaProcessor::loadFactoryPreset (int index)
{
    auto s = getSettings();
    applyFactoryPreset (s, index);
    applySettings (s, false);
    userPresetName.clear();
    userPresetSettings.reset();
}

void ChoppaProcessor::randomise()
{
    auto s = getSettings();
    juce::Random random;
    choppa::randomise (s, random);
    applySettings (s, false);
    userPresetName.clear();
    userPresetSettings.reset();
}

juce::File ChoppaProcessor::getUserPresetFolder() const
{
    return session.getRendersFolder().getChildFile ("Presets");
}

juce::StringArray ChoppaProcessor::getUserPresetNames() const
{
    juce::StringArray names;
    for (const auto& f : getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.choppa"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool ChoppaProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = vibe::ClipExporter::makeSafeFileName (rawName.trim()).substring (0, 60);
    if (name.isEmpty())
        return false;

    auto folder = getUserPresetFolder();
    if (! folder.createDirectory())
        return false;

    const auto settings = getSettings();
    auto tree = Parameters::toTree (settings, presetType);
    tree.setProperty ("name", name, nullptr);

    const auto xml = tree.createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (name + ".choppa")))
        return false;

    userPresetName = name;
    userPresetSettings = settings;
    return true;
}

bool ChoppaProcessor::loadUserPreset (const juce::String& name)
{
    const auto file = getUserPresetFolder().getChildFile (name + ".choppa");
    const auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr)
        return false;

    const auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.hasType (presetType))
        return false;

    auto s = getSettings();
    Parameters::fromTree (tree, s);
    applySettings (s, false);

    userPresetName = name;
    userPresetSettings = getSettings();
    return true;
}

juce::String ChoppaProcessor::getPresetDisplayName() const
{
    const auto s = getSettings();
    const int factory = matchFactoryPreset (s);
    if (factory >= 0)
        return factoryPresets()[(size_t) factory].name;

    if (userPresetSettings.has_value())
    {
        auto withBars = *userPresetSettings;
        withBars.volume = s.volume;
        withBars.mute = s.mute;
        if (UndoHistory::same (withBars, s))
            return userPresetName;
    }

    return "Custom";
}

//==============================================================================
void ChoppaProcessor::prepareToPlay (double sampleRate, int)
{
    session.prepare (sampleRate);
}

bool ChoppaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

void ChoppaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
juce::AudioProcessorEditor* ChoppaProcessor::createEditor()
{
    return new ChoppaEditor (*this);
}

void ChoppaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root (stateType);
    root.setProperty ("version", 1, nullptr);
    root.appendChild (parameters.copyState(), nullptr);

    juce::ValueTree levels (levelsType);
    {
        const juce::ScopedLock sl (levelsLock);
        juce::StringArray v, m;
        for (int i = 0; i < maxRepeats; ++i)
        {
            v.add (juce::String (volumes[(size_t) i], 3));
            m.add (mutes[(size_t) i] ? "1" : "0");
        }
        levels.setProperty ("volume", v.joinIntoString (" "), nullptr);
        levels.setProperty ("mute", m.joinIntoString (""), nullptr);
    }
    root.appendChild (levels, nullptr);

    juce::ValueTree sessionTree (sessionType);
    session.writeState (sessionTree);
    root.appendChild (sessionTree, nullptr);

    juce::MemoryOutputStream stream (destData, false);
    root.writeToStream (stream);
}

void ChoppaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto root = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);
    if (! root.hasType (stateType))
        return;

    const auto params = root.getChildWithName (parameters.state.getType());
    if (params.isValid())
        parameters.replaceState (params);

    if (const auto levels = root.getChildWithName (levelsType); levels.isValid())
    {
        const auto v = juce::StringArray::fromTokens (levels.getProperty ("volume").toString(), " ", "");
        const auto m = levels.getProperty ("mute").toString();

        const juce::ScopedLock sl (levelsLock);
        for (int i = 0; i < maxRepeats; ++i)
        {
            volumes[(size_t) i] = i < v.size() ? juce::jlimit (0.0f, 1.0f, v[i].getFloatValue()) : 1.0f;
            mutes[(size_t) i] = i < m.length() && m[i] == '1';
        }
    }

    ++levelsRevision;
    session.readState (root.getChildWithName (sessionType));
    session.requestRender();
}

} // namespace choppa

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new choppa::ChoppaProcessor();
}
