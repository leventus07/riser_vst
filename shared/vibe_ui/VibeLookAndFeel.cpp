namespace vibe
{

VibeLookAndFeel::VibeLookAndFeel (const Theme& t) : theme (t)
{
    setColour (juce::ResizableWindow::backgroundColourId, theme.background);
    setColour (juce::TextButton::buttonColourId, theme.panelLight);
    setColour (juce::TextButton::buttonOnColourId, theme.accent);
    setColour (juce::TextButton::textColourOffId, theme.textDim);
    setColour (juce::TextButton::textColourOnId, theme.background);
    setColour (juce::Slider::rotarySliderFillColourId, theme.accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, theme.outline);
    setColour (juce::Slider::thumbColourId, theme.accentLight);
    setColour (juce::TooltipWindow::backgroundColourId, theme.panelLight);
    setColour (juce::TooltipWindow::textColourId, theme.text);
    setColour (juce::TooltipWindow::outlineColourId, theme.outline);
    setColour (juce::Label::textColourId, theme.text);
}

void VibeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                        float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (6.0f);
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto area = bounds.withSizeKeepingCentre (size, size);
    const auto centre = area.getCentre();
    const float ringWidth = size * 0.055f;
    const float radius = size * 0.5f - ringWidth;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool hover = slider.isMouseOverOrDragging();

    // ring track
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour (theme.outline);
    g.strokePath (track, juce::PathStrokeType (ringWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value ring with gradient
    if (pos > 0.0f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
        juce::ColourGradient grad (theme.cool, area.getBottomLeft(), theme.accentLight, area.getTopRight(), false);
        grad.addColour (0.55, theme.accent);
        g.setGradientFill (grad);
        g.strokePath (value, juce::PathStrokeType (ringWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // knob face
    const float faceRadius = radius * 0.74f;
    const auto face = juce::Rectangle<float> (faceRadius * 2.0f, faceRadius * 2.0f).withCentre (centre);
    juce::ColourGradient faceGrad (theme.panelLight.brighter (0.25f), face.getTopLeft(),
                                   theme.background, face.getBottomRight(), true);
    g.setGradientFill (faceGrad);
    g.fillEllipse (face);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (face, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (hover ? 0.12f : 0.06f));
    g.drawEllipse (face.reduced (1.5f), 1.0f);

    // pointer on the ring
    const auto tip = centre.getPointOnCircumference (radius, angle);
    g.setColour (theme.accentLight);
    g.fillEllipse (juce::Rectangle<float> (ringWidth * 1.5f, ringWidth * 1.5f).withCentre (tip));
    g.setColour (theme.accentLight.withAlpha (0.25f));
    g.fillEllipse (juce::Rectangle<float> (ringWidth * 3.0f, ringWidth * 3.0f).withCentre (tip));
}

void VibeLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                            bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    const float corner = bounds.getHeight() * 0.5f;
    const bool on = button.getToggleState();

    auto base = on ? button.findColour (juce::TextButton::buttonOnColourId)
                   : button.findColour (juce::TextButton::buttonColourId);

    if (! button.isEnabled())
        base = base.withMultipliedAlpha (0.4f);
    else if (down)
        base = base.brighter (0.2f);
    else if (highlighted)
        base = base.brighter (0.1f);

    if (on)
    {
        juce::ColourGradient grad (base, bounds.getTopLeft(), base.interpolatedWith (theme.accentLight, 0.45f),
                                   bounds.getBottomRight(), false);
        g.setGradientFill (grad);
    }
    else
    {
        g.setColour (base);
    }

    g.fillRoundedRectangle (bounds, corner);

    g.setColour (on ? base.brighter (0.3f).withAlpha (0.6f) : theme.outline);
    g.drawRoundedRectangle (bounds, corner, 1.0f);
}

void VibeLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const bool on = button.getToggleState();
    auto colour = button.findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId);

    if (button.isMouseOver() && ! on)
        colour = theme.text;

    if (! button.isEnabled())
        colour = colour.withMultipliedAlpha (0.5f);

    g.setColour (colour);
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (6, 0), juce::Justification::centred, 1);
}

juce::Font VibeLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return Theme::font (juce::jlimit (10.0f, 15.0f, (float) buttonHeight * 0.46f), true);
}

juce::TextLayout VibeLookAndFeel::layoutTooltip (const juce::String& text, juce::Colour colour, float maxWidth)
{
    juce::AttributedString s;
    s.setJustification (juce::Justification::topLeft);

    const auto lines = juce::StringArray::fromLines (text);
    for (int i = 0; i < lines.size(); ++i)
    {
        const bool title = i == 0 && lines.size() > 1;
        s.append (lines[i] + (i < lines.size() - 1 ? "\n" : ""),
                  Theme::font (title ? 13.5f : 12.5f, title), colour.withAlpha (title ? 1.0f : 0.85f));
    }

    juce::TextLayout tl;
    tl.createLayout (s, maxWidth);
    return tl;
}

juce::Rectangle<int> VibeLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                        juce::Rectangle<int> parentArea)
{
    const auto tl = layoutTooltip (tipText, juce::Colours::white, 300.0f);
    const auto w = (int) (tl.getWidth() + 20.0f);
    const auto h = (int) (tl.getHeight() + 14.0f);

    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6,
                                 w, h)
        .constrainedWithin (parentArea);
}

void VibeLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto bounds = juce::Rectangle<int> (width, height).toFloat();
    g.setColour (theme.panelLight);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (theme.accent.withAlpha (0.5f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    layoutTooltip (text, theme.text, (float) width - 20.0f)
        .draw (g, bounds.reduced (10.0f, 7.0f));
}

} // namespace vibe
