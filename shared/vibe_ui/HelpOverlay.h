#pragma once

namespace vibe
{

/** "?" quick guide: a dark sheet over the plugin with numbered steps. Click to close. */
class HelpOverlay : public juce::Component
{
public:
    HelpOverlay (const Theme& theme, juce::String title, juce::StringArray steps, juce::String footer);

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override  { setVisible (false); }
    bool keyPressed (const juce::KeyPress&) override { setVisible (false); return true; }

private:
    Theme theme;
    juce::String title, footer;
    juce::StringArray steps;
};

} // namespace vibe
