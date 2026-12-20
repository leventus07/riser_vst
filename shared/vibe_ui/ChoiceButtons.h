#pragma once

namespace vibe
{

/** A row of pill buttons that selects one option of a choice parameter
    (e.g. CLASSIC / PHONE / CHORUS). Automation and undo work as usual. */
class ChoiceButtons : public juce::Component
{
public:
    ChoiceButtons (juce::RangedAudioParameter& parameter, const juce::StringArray& labels,
                   const juce::StringArray& tooltips, float gap = 6.0f);

    /** Called after a click has set the parameter. */
    std::function<void (int index)> onUserClick;

    juce::TextButton& getButton (int index)    { return *buttons[index]; }
    int getNumButtons() const noexcept         { return buttons.size(); }

    void resized() override;

private:
    void showIndex (int index);

    juce::OwnedArray<juce::TextButton> buttons;
    juce::ParameterAttachment attachment;
    float gap;
};

} // namespace vibe
