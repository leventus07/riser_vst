#pragma once

namespace vibe
{

/** One line at the bottom: state ("Ready: drag into your DAW · 48 kHz"), short help while
    hovering a control, and short messages after clicks. Text between *stars* is highlighted. */
class StatusBar : public juce::Component,
                  private juce::Timer
{
public:
    explicit StatusBar (const Theme& theme);

    void setStateText (const juce::String& text);         ///< shown when nothing else is
    void setHoverText (const juce::String& text);         ///< empty = none
    void flashMessage (const juce::String& text, int milliseconds = 4000);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    const juce::String& currentText() const;

    Theme theme;
    juce::String stateText, hoverText, message;
};

/** Mouse listener that shows the first tooltip line of the hovered control in a StatusBar. */
class HoverHelp : public juce::MouseListener
{
public:
    explicit HoverHelp (StatusBar& bar) : statusBar (bar) {}

    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    StatusBar& statusBar;
};

} // namespace vibe
