#pragma once

namespace vibe
{

/** Colours of one plugin. All plugins share the dark base, each has its own accent. */
struct Theme
{
    juce::Colour background  { 0xff0e1016 };
    juce::Colour panel       { 0xff161922 };
    juce::Colour panelLight  { 0xff1e2230 };
    juce::Colour outline     { 0xff2a2f3d };
    juce::Colour text        { 0xffe8ebf2 };
    juce::Colour textDim     { 0xff8a92a6 };
    juce::Colour accent      { 0xffff8a3d };   // main colour of the plugin
    juce::Colour accentLight { 0xffffd166 };   // end of the accent gradient
    juce::Colour cool        { 0xff6c7bff };   // used for the dark/far end of clips
    juce::Colour raw         { 0xffb9c0d0 };   // RAW waveform

    /** RISER - preVerse: warm orange -> amber. */
    static Theme preVerse() { return {}; }

    /** Font helpers (JUCE 8+ API). */
    static juce::Font font (float height, bool bold = false)
    {
        auto options = juce::FontOptions (height);
        return juce::Font (bold ? options.withStyle ("Bold") : options);
    }
};

} // namespace vibe
