#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ChoppaSettings.h"

namespace choppa
{

/** All automatable parameters of RISER - choppa, in one table.

    Every entry knows its id, how it looks in the DAW and how it maps onto Settings, so the
    processor, presets, undo and the dice all use the same code. IDs must never change
    (saved projects and automation refer to them).
*/
namespace Parameters
{
    struct Spec
    {
        enum class Kind { floating, integer, boolean, choice };

        const char* id;
        const char* name;
        Kind kind;
        float minimum = 0.0f, maximum = 1.0f, step = 0.0f, defaultValue = 0.0f;
        juce::StringArray choices;
        std::function<float (const Settings&)> get;        ///< in parameter units (%, Hz, index ...)
        std::function<void (Settings&, float)> set;
        bool automatable = true;
        const char* unit = "";
        float skewCentre = 0.0f;                            ///< > 0: logarithmic-ish knob (Hz)
    };

    const std::vector<Spec>& all();
    const Spec* find (const juce::String& id);

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    /** Reads every parameter (lock-free, any thread). The bars are not parameters. */
    void read (const juce::AudioProcessorValueTreeState&, Settings&);

    /** Sets every parameter that differs from `settings` (message thread, with gestures). */
    void write (juce::AudioProcessorValueTreeState&, const Settings&);

    /** Preset file contents: id -> value for every parameter. */
    juce::ValueTree toTree (const Settings&, const juce::Identifier& type);
    void fromTree (const juce::ValueTree&, Settings&);

    // Choice labels shown in the window
    extern const juce::StringArray gridChoices, timingChoices, toneModeChoices, rushChoices, tapeDirChoices,
                                   tapeScopeChoices, arpChordChoices, arpDirChoices, octaveDirChoices,
                                   octaveBlendChoices, dirtModeChoices, rampChoices, spaceRampChoices,
                                   wideModeChoices, panChoices, spaceSizeChoices, spaceModeChoices,
                                   riserTargetChoices;

    /** The parameter ids of one module: on/off, knob, and its option parameters. */
    struct ModuleIds { const char* on; const char* amount; };
    const ModuleIds& moduleIds (int module);
}

} // namespace choppa
