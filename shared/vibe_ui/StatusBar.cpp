namespace vibe
{

StatusBar::StatusBar (const Theme& t) : theme (t)
{
    setInterceptsMouseClicks (false, false);
}

void StatusBar::setStateText (const juce::String& t)  { if (t != stateText) { stateText = t; repaint(); } }
void StatusBar::setHoverText (const juce::String& t)  { if (t != hoverText) { hoverText = t; repaint(); } }

void StatusBar::flashMessage (const juce::String& t, int ms)
{
    message = t;
    startTimer (ms);
    repaint();
}

void StatusBar::timerCallback()
{
    stopTimer();
    message.clear();
    repaint();
}

const juce::String& StatusBar::currentText() const
{
    if (message.isNotEmpty())   return message;
    if (hoverText.isNotEmpty()) return hoverText;
    return stateText;
}

void StatusBar::paint (juce::Graphics& g)
{
    // Text between *stars* is drawn in the accent colour.
    const auto& text = currentText();
    juce::AttributedString s;
    s.setJustification (juce::Justification::centredLeft);
    s.setWordWrap (juce::AttributedString::none);

    const auto font = Theme::font (13.0f);
    const auto bold = Theme::font (13.0f, true);
    bool highlight = false;
    juce::String part;

    auto flush = [&]
    {
        if (part.isNotEmpty())
            s.append (part, highlight ? bold : font, highlight ? theme.accentLight : theme.textDim);
        part.clear();
    };

    for (auto c : text)
    {
        if (c == '*') { flush(); highlight = ! highlight; }
        else          part += juce::String::charToString (c);
    }

    flush();
    s.draw (g, getLocalBounds().toFloat().reduced (4.0f, 0.0f));
}

void HoverHelp::mouseEnter (const juce::MouseEvent& e)
{
    for (auto* c = e.eventComponent; c != nullptr; c = c->getParentComponent())
    {
        if (auto* client = dynamic_cast<juce::TooltipClient*> (c))
        {
            const auto tip = client->getTooltip();
            if (tip.isNotEmpty())
            {
                statusBar.setHoverText (juce::StringArray::fromLines (tip)[0]);
                return;
            }
        }
    }

    statusBar.setHoverText ({});
}

void HoverHelp::mouseExit (const juce::MouseEvent&)
{
    statusBar.setHoverText ({});
}

} // namespace vibe
