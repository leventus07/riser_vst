#pragma once

namespace vibe
{

/** Own look: dark panels, pill buttons, a ring knob in the plugin's accent colour. */
class VibeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit VibeLookAndFeel (const Theme& theme);

    const Theme& getTheme() const noexcept { return theme; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPosProportional,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawButtonText (juce::Graphics&, juce::TextButton&, bool shouldDrawButtonAsHighlighted,
                         bool shouldDrawButtonAsDown) override;

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                           juce::Rectangle<int> parentArea) override;

private:
    static juce::TextLayout layoutTooltip (const juce::String& text, juce::Colour colour, float maxWidth);

    Theme theme;
};

} // namespace vibe
