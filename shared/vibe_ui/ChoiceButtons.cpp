namespace vibe
{

ChoiceButtons::ChoiceButtons (juce::RangedAudioParameter& parameter, const juce::StringArray& labels,
                              const juce::StringArray& tooltips, float gapToUse)
    : attachment (parameter, [this] (float value) { showIndex (juce::roundToInt (value)); }, nullptr),
      gap (gapToUse)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (labels[i]));
        b->setTooltip (tooltips[i]);
        b->setClickingTogglesState (false);
        b->onClick = [this, i]
        {
            attachment.setValueAsCompleteGesture ((float) i);
            showIndex (i);

            if (onUserClick)
                onUserClick (i);
        };
        addAndMakeVisible (b);
    }

    attachment.sendInitialUpdate();
}

void ChoiceButtons::showIndex (int index)
{
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == index, juce::dontSendNotification);
}

void ChoiceButtons::resized()
{
    const int n = buttons.size();
    if (n == 0)
        return;

    auto area = getLocalBounds().toFloat();
    const float w = (area.getWidth() - gap * (float) (n - 1)) / (float) n;

    for (int i = 0; i < n; ++i)
    {
        buttons[i]->setBounds (area.removeFromLeft (w).toNearestInt());
        area.removeFromLeft (gap);
    }
}

} // namespace vibe
