#pragma once

namespace vibe
{

/** The big main knob. Drag up/down, scroll, arrow keys; double-click resets.
    Shows two lines of text in its centre (e.g. "50 %" and "2.3 s"). */
class BigKnob : public juce::Slider
{
public:
    BigKnob();

    /** Returns the two centre lines for a value. */
    std::function<std::pair<juce::String, juce::String> (double)> getCentreText;
    double keyboardStep = 3.0;

    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
};

} // namespace vibe
