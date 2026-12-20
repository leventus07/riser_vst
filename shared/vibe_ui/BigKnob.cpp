namespace vibe
{

BigKnob::BigKnob()
    : juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox)
{
    setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    setMouseDragSensitivity (220);
    setVelocityBasedMode (false);
    setScrollWheelEnabled (true);
    setWantsKeyboardFocus (true);
}

void BigKnob::paint (juce::Graphics& g)
{
    juce::Slider::paint (g);

    if (! getCentreText)
        return;

    const auto [top, bottom] = getCentreText (getValue());
    const auto area = getLocalBounds().toFloat();
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    auto textArea = area.withSizeKeepingCentre (size * 0.6f, size * 0.42f);

    auto* lf = dynamic_cast<VibeLookAndFeel*> (&getLookAndFeel());
    const auto textColour = lf != nullptr ? lf->getTheme().text : juce::Colours::white;
    const auto dimColour  = lf != nullptr ? lf->getTheme().textDim : juce::Colours::grey;

    g.setColour (textColour);
    g.setFont (Theme::font (size * 0.15f, true));
    g.drawFittedText (top, textArea.removeFromTop (textArea.getHeight() * 0.55f).toNearestInt(),
                      juce::Justification::centredBottom, 1);

    g.setColour (dimColour);
    g.setFont (Theme::font (size * 0.105f));
    g.drawFittedText (bottom, textArea.toNearestInt(), juce::Justification::centredTop, 1);
}

bool BigKnob::keyPressed (const juce::KeyPress& key)
{
    const auto code = key.getKeyCode();

    if (code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey)
    {
        setValue (getValue() + keyboardStep, juce::sendNotificationSync);
        return true;
    }

    if (code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey)
    {
        setValue (getValue() - keyboardStep, juce::sendNotificationSync);
        return true;
    }

    return juce::Slider::keyPressed (key);
}

} // namespace vibe
