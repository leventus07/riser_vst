#include "ChoppaParameters.h"

namespace choppa
{
namespace Parameters
{

const juce::StringArray gridChoices        { "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" };
const juce::StringArray timingChoices      { "STRAIGHT", "DOT", "TRIP" };
const juce::StringArray toneModeChoices    { "PITCH", "FORMANT", "BOTH" };
const juce::StringArray rushChoices        { "FASTER", "SLOWER", "SCATTER" };
const juce::StringArray tapeDirChoices     { "STOP", "START" };
const juce::StringArray tapeScopeChoices   { "FIRST", "LAST", "ALL" };
const juce::StringArray arpChordChoices    { "MIN", "MAJ", "KEY" };
const juce::StringArray arpDirChoices      { "UP", "DOWN", "RANDOM" };
const juce::StringArray octaveDirChoices   { "DOWN", "UP" };
const juce::StringArray octaveBlendChoices { "+DRY", "ONLY" };
const juce::StringArray dirtModeChoices    { "DRIVE", "CRUSH" };
const juce::StringArray rampChoices        { "STEADY", "GROW", "FADE" };
const juce::StringArray spaceRampChoices   { "STEADY", "GROW", "FADE", "LAST ONLY" };
const juce::StringArray wideModeChoices    { "WIDE", "CHORUS", "FLANGER", "PHASER" };
const juce::StringArray panChoices         { "PING-PONG", "L-C-R-C", "LL-RR", "RANDOM" };
const juce::StringArray spaceSizeChoices   { "ROOM", "HUGE" };
const juce::StringArray spaceModeChoices   { "RISER", "GATE" };
const juce::StringArray riserTargetChoices { "TO WORD", "TO FIRST" };

namespace
{
    using Kind = Spec::Kind;

    Spec makeBool (const char* id, const char* name, bool def,
                   std::function<float (const Settings&)> get, std::function<void (Settings&, float)> set)
    {
        Spec s { id, name, Kind::boolean, 0.0f, 1.0f, 1.0f, def ? 1.0f : 0.0f, {}, std::move (get), std::move (set) };
        return s;
    }

    Spec makeChoice (const char* id, const char* name, const juce::StringArray& choices, int def,
                     std::function<float (const Settings&)> get, std::function<void (Settings&, float)> set)
    {
        Spec s { id, name, Kind::choice, 0.0f, (float) (choices.size() - 1), 1.0f, (float) def, choices, std::move (get), std::move (set) };
        return s;
    }

    Spec makeFloat (const char* id, const char* name, float lo, float hi, float step, float def, const char* unit,
                    std::function<float (const Settings&)> get, std::function<void (Settings&, float)> set)
    {
        Spec s { id, name, Kind::floating, lo, hi, step, def, {}, std::move (get), std::move (set) };
        s.unit = unit;
        return s;
    }

    Spec makeInt (const char* id, const char* name, int lo, int hi, int def,
                  std::function<float (const Settings&)> get, std::function<void (Settings&, float)> set,
                  bool automatable = true)
    {
        Spec s { id, name, Kind::integer, (float) lo, (float) hi, 1.0f, (float) def, {}, std::move (get), std::move (set) };
        s.automatable = automatable;
        return s;
    }

    int asIndex (float v) { return juce::roundToInt (v); }

    /** on/off + 0..100 % knob of a module */
    void addModule (std::vector<Spec>& v, Module m, const char* onId, const char* onName,
                    const char* amountId, const char* amountName, float defaultPercent, bool defaultOn = false)
    {
        v.push_back (makeBool (onId, onName, defaultOn,
            [m] (const Settings& s) { return s.on[(size_t) m] ? 1.0f : 0.0f; },
            [m] (Settings& s, float x) { s.on[(size_t) m] = x > 0.5f; }));

        if (amountId != nullptr)
            v.push_back (makeFloat (amountId, amountName, 0.0f, 100.0f, 0.1f, defaultPercent, "%",
                [m] (const Settings& s) { return (float) (s.amount[(size_t) m] * 100.0); },
                [m] (Settings& s, float x) { s.amount[(size_t) m] = x / 100.0; }));
    }

    std::vector<Spec> buildTable()
    {
        std::vector<Spec> v;

        // --- main ---------------------------------------------------------------------------------
        v.push_back (makeInt ("repeats", "Repeats", 1, maxRepeats, 2,
            [] (const Settings& s) { return (float) s.repeats; }, [] (Settings& s, float x) { s.repeats = asIndex (x); }));
        v.push_back (makeChoice ("grid", "Grid", gridChoices, 2,
            [] (const Settings& s) { return (float) s.grid; }, [] (Settings& s, float x) { s.grid = asIndex (x); }));
        v.push_back (makeChoice ("timing", "Timing", timingChoices, 0,
            [] (const Settings& s) { return (float) s.timing; }, [] (Settings& s, float x) { s.timing = (Timing) asIndex (x); }));
        v.push_back (makeBool ("full", "Full Syllable", false,
            [] (const Settings& s) { return s.full ? 1.0f : 0.0f; }, [] (Settings& s, float x) { s.full = x > 0.5f; }));
        v.push_back (makeBool ("fitBeat", "Fit Beat", true,
            [] (const Settings& s) { return s.fitBeat ? 1.0f : 0.0f; }, [] (Settings& s, float x) { s.fitBeat = x > 0.5f; }));
        v.push_back (makeFloat ("tone", "Tone", -12.0f, 12.0f, 0.5f, 0.0f, "st",
            [] (const Settings& s) { return (float) s.tone; }, [] (Settings& s, float x) { s.tone = x; }));
        v.push_back (makeFloat ("build", "Build", -100.0f, 100.0f, 1.0f, 42.0f, "",
            [] (const Settings& s) { return (float) (s.build * 100.0); }, [] (Settings& s, float x) { s.build = x / 100.0; }));
        v.push_back (makeFloat ("length", "Length", 5.0f, 200.0f, 1.0f, 73.0f, "%",
            [] (const Settings& s) { return (float) (s.length * 100.0); }, [] (Settings& s, float x) { s.length = x / 100.0; }));
        v.push_back (makeChoice ("toneMode", "Tone Mode", toneModeChoices, 1,
            [] (const Settings& s) { return (float) s.toneMode; }, [] (Settings& s, float x) { s.toneMode = (ToneMode) asIndex (x); }));

        // --- RHYTHM -------------------------------------------------------------------------------
        addModule (v, rush, "rushOn", "Rush On", "rushSpeed", "Rush Speed", 60.0f);
        v.push_back (makeChoice ("rushMode", "Rush Mode", rushChoices, 0,
            [] (const Settings& s) { return (float) s.rushMode; }, [] (Settings& s, float x) { s.rushMode = (RushMode) asIndex (x); }));
        v.push_back (makeInt ("rushSeed", "Rush Seed", 0, 999, 1,
            [] (const Settings& s) { return (float) s.rushSeed; }, [] (Settings& s, float x) { s.rushSeed = asIndex (x); }, false));

        addModule (v, tape, "tapeOn", "Tape On", "tapeTime", "Tape Time", 60.0f);
        v.push_back (makeChoice ("tapeDirection", "Tape Direction", tapeDirChoices, 0,
            [] (const Settings& s) { return s.tapeStart ? 1.0f : 0.0f; }, [] (Settings& s, float x) { s.tapeStart = asIndex (x) == 1; }));
        v.push_back (makeChoice ("tapeScope", "Tape Repeats", tapeScopeChoices, 1,
            [] (const Settings& s) { return (float) s.tapeScope; }, [] (Settings& s, float x) { s.tapeScope = (TapeScope) asIndex (x); }));

        // --- PITCH --------------------------------------------------------------------------------
        addModule (v, arp, "arpOn", "Arp On", nullptr, nullptr, 0.0f);
        v.push_back (makeInt ("arpNotes", "Arp Notes", 2, 4, 4,
            [] (const Settings& s) { return (float) s.arpNotes; }, [] (Settings& s, float x) { s.arpNotes = asIndex (x); }));
        v.push_back (makeChoice ("arpChord", "Arp Chord", arpChordChoices, 0,
            [] (const Settings& s) { return (float) s.arpChord; }, [] (Settings& s, float x) { s.arpChord = (ArpChord) asIndex (x); }));
        v.push_back (makeChoice ("arpDirection", "Arp Direction", arpDirChoices, 0,
            [] (const Settings& s) { return (float) s.arpDir; }, [] (Settings& s, float x) { s.arpDir = (ArpDir) asIndex (x); }));
        v.push_back (makeInt ("arpSeed", "Arp Seed", 0, 999, 1,
            [] (const Settings& s) { return (float) s.arpSeed; }, [] (Settings& s, float x) { s.arpSeed = asIndex (x); }, false));

        addModule (v, octave, "octaveOn", "Octave On", "octaveMix", "Octave Mix", 50.0f);
        v.push_back (makeChoice ("octaveDirection", "Octave Direction", octaveDirChoices, 0,
            [] (const Settings& s) { return s.octaveUp ? 1.0f : 0.0f; }, [] (Settings& s, float x) { s.octaveUp = asIndex (x) == 1; }));
        v.push_back (makeChoice ("octaveBlend", "Octave Blend", octaveBlendChoices, 0,
            [] (const Settings& s) { return s.octaveDry ? 0.0f : 1.0f; }, [] (Settings& s, float x) { s.octaveDry = asIndex (x) == 0; }));

        // --- COLOR --------------------------------------------------------------------------------
        addModule (v, dirt, "dirtOn", "Dirt On", "dirtAmount", "Dirt Amount", 45.0f);
        v.push_back (makeChoice ("dirtMode", "Dirt Mode", dirtModeChoices, 0,
            [] (const Settings& s) { return (float) s.dirtMode; }, [] (Settings& s, float x) { s.dirtMode = (DirtMode) asIndex (x); }));
        v.push_back (makeChoice ("dirtShape", "Dirt Shape", rampChoices, 2,
            [] (const Settings& s) { return (float) s.dirtRamp; }, [] (Settings& s, float x) { s.dirtRamp = (Ramp) asIndex (x); }));

        addModule (v, phone, "phoneOn", "Phone On", "phoneMix", "Phone Mix", 70.0f, true);
        {
            auto lo = makeFloat ("phoneLow", "Phone Low Cut", 100.0f, 10000.0f, 1.0f, 450.0f, "Hz",
                [] (const Settings& s) { return (float) s.phoneLowHz; }, [] (Settings& s, float x) { s.phoneLowHz = x; });
            lo.skewCentre = 1000.0f;
            v.push_back (lo);
            auto hi = makeFloat ("phoneHigh", "Phone High Cut", 100.0f, 10000.0f, 1.0f, 2000.0f, "Hz",
                [] (const Settings& s) { return (float) s.phoneHighHz; }, [] (Settings& s, float x) { s.phoneHighHz = x; });
            hi.skewCentre = 1000.0f;
            v.push_back (hi);
        }
        v.push_back (makeChoice ("phoneShape", "Phone Shape", rampChoices, 2,
            [] (const Settings& s) { return (float) s.phoneRamp; }, [] (Settings& s, float x) { s.phoneRamp = (Ramp) asIndex (x); }));

        // --- STEREO -------------------------------------------------------------------------------
        addModule (v, wide, "wideOn", "Wide On", "wideDepth", "Wide Depth", 60.0f);
        v.push_back (makeChoice ("wideMode", "Wide Mode", wideModeChoices, 0,
            [] (const Settings& s) { return (float) s.wideMode; }, [] (Settings& s, float x) { s.wideMode = (WideMode) asIndex (x); }));
        v.push_back (makeChoice ("wideShape", "Wide Shape", rampChoices, 0,
            [] (const Settings& s) { return (float) s.wideRamp; }, [] (Settings& s, float x) { s.wideRamp = (Ramp) asIndex (x); }));

        addModule (v, pan, "panOn", "Pan On", "panWidth", "Pan Width", 65.0f, true);
        v.push_back (makeChoice ("panPattern", "Pan Pattern", panChoices, 0,
            [] (const Settings& s) { return (float) s.panPattern; }, [] (Settings& s, float x) { s.panPattern = (PanPattern) asIndex (x); }));
        v.push_back (makeInt ("panSeed", "Pan Seed", 0, 999, 1,
            [] (const Settings& s) { return (float) s.panSeed; }, [] (Settings& s, float x) { s.panSeed = asIndex (x); }, false));

        // --- SPACE --------------------------------------------------------------------------------
        addModule (v, space, "spaceOn", "Space On", "spaceMix", "Space Mix", 30.0f, true);
        v.push_back (makeChoice ("spaceSize", "Space Size", spaceSizeChoices, 1,
            [] (const Settings& s) { return (float) s.spaceSize; }, [] (Settings& s, float x) { s.spaceSize = (SpaceSize) asIndex (x); }));
        v.push_back (makeChoice ("spaceMode", "Space Mode", spaceModeChoices, 0,
            [] (const Settings& s) { return (float) s.spaceMode; }, [] (Settings& s, float x) { s.spaceMode = (SpaceMode) asIndex (x); }));
        v.push_back (makeChoice ("riserLength", "Riser Length", { "SHORTEST", "SHORT", "LONG", "LONGEST" }, 3,
            [] (const Settings& s) { return (float) s.riserLength; }, [] (Settings& s, float x) { s.riserLength = asIndex (x); }));
        v.push_back (makeChoice ("riserTarget", "Riser Target", riserTargetChoices, 0,
            [] (const Settings& s) { return (float) s.riserTarget; }, [] (Settings& s, float x) { s.riserTarget = (RiserTarget) asIndex (x); }));
        v.push_back (makeChoice ("spaceShape", "Space Shape", spaceRampChoices, 1,
            [] (const Settings& s) { return (float) s.spaceRamp; }, [] (Settings& s, float x) { s.spaceRamp = (Ramp) asIndex (x); }));

        return v;
    }
}

const std::vector<Spec>& all()
{
    static const std::vector<Spec> table = buildTable();
    return table;
}

const Spec* find (const juce::String& id)
{
    for (const auto& s : all())
        if (id == s.id)
            return &s;
    return nullptr;
}

const ModuleIds& moduleIds (int module)
{
    static const ModuleIds ids[numModules] = {
        { "rushOn", "rushSpeed" }, { "tapeOn", "tapeTime" }, { "arpOn", "arpNotes" }, { "octaveOn", "octaveMix" },
        { "dirtOn", "dirtAmount" }, { "phoneOn", "phoneMix" }, { "wideOn", "wideDepth" }, { "panOn", "panWidth" },
        { "spaceOn", "spaceMix" }
    };
    return ids[juce::jlimit (0, numModules - 1, module)];
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    for (const auto& s : all())
    {
        const ParameterID id { s.id, 1 };

        switch (s.kind)
        {
            case Kind::boolean:
                layout.add (std::make_unique<AudioParameterBool> (id, s.name, s.defaultValue > 0.5f));
                break;

            case Kind::choice:
                layout.add (std::make_unique<AudioParameterChoice> (id, s.name, s.choices, (int) s.defaultValue));
                break;

            case Kind::integer:
                layout.add (std::make_unique<AudioParameterInt> (id, s.name, (int) s.minimum, (int) s.maximum, (int) s.defaultValue,
                                                                 AudioParameterIntAttributes().withAutomatable (s.automatable)));
                break;

            case Kind::floating:
            {
                NormalisableRange<float> range (s.minimum, s.maximum, s.step);
                if (s.skewCentre > 0.0f)
                    range.setSkewForCentre (s.skewCentre);

                const String unit (s.unit);
                const float step = s.step;
                layout.add (std::make_unique<AudioParameterFloat> (id, s.name, range, s.defaultValue,
                    AudioParameterFloatAttributes()
                        .withLabel (unit)
                        .withStringFromValueFunction ([step] (float v, int)
                        {
                            return step >= 1.0f ? String (roundToInt (v)) : String (v, 1);
                        })));
                break;
            }
        }
    }

    return layout;
}

void read (const juce::AudioProcessorValueTreeState& state, Settings& settings)
{
    for (const auto& s : all())
        if (auto* raw = state.getRawParameterValue (s.id))
            s.set (settings, raw->load());
}

void write (juce::AudioProcessorValueTreeState& state, const Settings& settings)
{
    for (const auto& s : all())
    {
        auto* param = state.getParameter (s.id);
        if (param == nullptr)
            continue;

        const float target = param->convertTo0to1 (s.get (settings));
        if (std::abs (param->getValue() - target) < 1.0e-6f)
            continue;

        param->beginChangeGesture();
        param->setValueNotifyingHost (target);
        param->endChangeGesture();
    }
}

juce::ValueTree toTree (const Settings& settings, const juce::Identifier& type)
{
    juce::ValueTree tree (type);
    tree.setProperty ("version", 1, nullptr);

    for (const auto& s : all())
        tree.setProperty (s.id, s.get (settings), nullptr);

    return tree;
}

void fromTree (const juce::ValueTree& tree, Settings& settings)
{
    for (const auto& s : all())
        if (tree.hasProperty (s.id))
            s.set (settings, juce::jlimit (s.minimum, s.maximum, (float) tree.getProperty (s.id)));
}

} // namespace Parameters
} // namespace choppa
