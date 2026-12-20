#pragma once

namespace vibe
{

/** The "DRAG INTO DAW" bar. Starts an external file drag when the mouse is dragged off it. */
class DragOutStrip : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    explicit DragOutStrip (const Theme& theme);

    void setReady (bool isReady, const juce::String& text);

    /** Called when a drag starts; should perform the external drag. */
    std::function<void()> onStartDrag;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    Theme theme;
    bool ready = false, hover = false, dragStarted = false;
    juce::String text;
};

/** Small square button with a folder icon (opens the folder with the exported clips). */
class FolderButton : public juce::Button
{
public:
    explicit FolderButton (const Theme& theme);
    void paintButton (juce::Graphics&, bool isHighlighted, bool isDown) override;

private:
    Theme theme;
};

/** Starts an external drag of one file (WAV) into the DAW. Returns false if it could not start. */
bool performClipDrag (const juce::File& file, juce::Component* source);

} // namespace vibe
