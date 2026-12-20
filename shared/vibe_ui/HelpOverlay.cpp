namespace vibe
{

HelpOverlay::HelpOverlay (const Theme& t, juce::String titleText, juce::StringArray stepTexts, juce::String footerText)
    : theme (t), title (std::move (titleText)), footer (std::move (footerText)), steps (std::move (stepTexts))
{
    setWantsKeyboardFocus (true);
}

void HelpOverlay::paint (juce::Graphics& g)
{
    g.fillAll (theme.background.withAlpha (0.98f));

    auto area = getLocalBounds().reduced (40, 28).toFloat();

    g.setColour (theme.accentLight);
    g.setFont (Theme::font (20.0f, true));
    g.drawText (title, area.removeFromTop (30.0f), juce::Justification::centredLeft);
    area.removeFromTop (8.0f);

    for (int i = 0; i < steps.size(); ++i)
    {
        auto row = area.removeFromTop (juce::jmin (52.0f, area.getHeight() / (float) juce::jmax (1, steps.size() - i)));
        auto badge = row.removeFromLeft (26.0f).withSizeKeepingCentre (22.0f, 22.0f).withY (row.getY() + 2.0f);

        g.setColour (theme.accent);
        g.fillEllipse (badge);
        g.setColour (theme.background);
        g.setFont (Theme::font (13.0f, true));
        g.drawText (juce::String (i + 1), badge, juce::Justification::centred);

        juce::AttributedString text;
        text.setWordWrap (juce::AttributedString::byWord);
        text.append (steps[i], Theme::font (14.0f), theme.text);
        text.draw (g, row.reduced (10.0f, 0.0f).withTrimmedTop (2.0f));
    }

    g.setColour (theme.textDim);
    g.setFont (Theme::font (12.5f));
    g.drawFittedText (footer, getLocalBounds().reduced (40, 14).removeFromBottom (36), juce::Justification::centredLeft, 2);
}

} // namespace vibe
