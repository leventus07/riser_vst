namespace vibe
{

DragOutStrip::DragOutStrip (const Theme& t) : theme (t)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void DragOutStrip::setReady (bool isReady, const juce::String& newText)
{
    if (ready != isReady || text != newText)
    {
        ready = isReady;
        text = newText;
        setMouseCursor (ready ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void DragOutStrip::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const float corner = 10.0f;

    if (ready)
    {
        juce::ColourGradient grad (theme.accent.withAlpha (hover ? 0.95f : 0.8f), bounds.getTopLeft(),
                                   theme.accentLight.withAlpha (hover ? 0.95f : 0.8f), bounds.getBottomRight(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (bounds, corner);
    }
    else
    {
        g.setColour (theme.panel);
        g.fillRoundedRectangle (bounds, corner);
        g.setColour (theme.outline);
        g.drawRoundedRectangle (bounds, corner, 1.0f);
    }

    // simple "drag" arrow icon
    const auto iconArea = bounds.withWidth (bounds.getHeight()).reduced (bounds.getHeight() * 0.28f).translated (8.0f, 0.0f);
    juce::Path arrow;
    arrow.addArrow ({ iconArea.getCentreX(), iconArea.getY(), iconArea.getCentreX(), iconArea.getBottom() },
                    2.2f, iconArea.getWidth() * 0.7f, iconArea.getHeight() * 0.45f);
    g.setColour (ready ? theme.background : theme.textDim);
    g.fillPath (arrow);

    g.setFont (Theme::font (15.0f, true));
    g.drawFittedText (text, getLocalBounds().reduced ((int) bounds.getHeight() + 6, 0), juce::Justification::centred, 1);
}

void DragOutStrip::mouseEnter (const juce::MouseEvent&) { hover = true;  repaint(); }
void DragOutStrip::mouseExit (const juce::MouseEvent&)  { hover = false; repaint(); }
void DragOutStrip::mouseDown (const juce::MouseEvent&)  { dragStarted = false; }

void DragOutStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (ready && ! dragStarted && e.getDistanceFromDragStart() > 4)
    {
        dragStarted = true;
        if (onStartDrag)
            onStartDrag();
    }
}

FolderButton::FolderButton (const Theme& t) : juce::Button ("folder"), theme (t)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void FolderButton::paintButton (juce::Graphics& g, bool isHighlighted, bool isDown)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const float corner = 10.0f;

    g.setColour (isHighlighted ? theme.panel.brighter (0.08f) : theme.panel);
    g.fillRoundedRectangle (bounds, corner);
    g.setColour (isHighlighted ? theme.accent.withAlpha (0.8f) : theme.outline);
    g.drawRoundedRectangle (bounds, corner, 1.0f);

    // folder icon: tab on the top left, body below
    const float h = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.42f;
    const float w = h * 1.3f;
    auto icon = juce::Rectangle<float> (w, h).withCentre (bounds.getCentre()).translated (0.0f, isDown ? 1.0f : 0.0f);

    juce::Path folder;
    const float tabW = w * 0.42f, tabH = h * 0.2f;
    folder.startNewSubPath (icon.getX(), icon.getY() + tabH);
    folder.lineTo (icon.getX(), icon.getY() + 1.5f);
    folder.quadraticTo (icon.getX(), icon.getY(), icon.getX() + 1.5f, icon.getY());
    folder.lineTo (icon.getX() + tabW, icon.getY());
    folder.lineTo (icon.getX() + tabW + tabH, icon.getY() + tabH);
    folder.lineTo (icon.getRight() - 1.5f, icon.getY() + tabH);
    folder.quadraticTo (icon.getRight(), icon.getY() + tabH, icon.getRight(), icon.getY() + tabH + 1.5f);
    folder.lineTo (icon.getRight(), icon.getBottom() - 1.5f);
    folder.quadraticTo (icon.getRight(), icon.getBottom(), icon.getRight() - 1.5f, icon.getBottom());
    folder.lineTo (icon.getX() + 1.5f, icon.getBottom());
    folder.quadraticTo (icon.getX(), icon.getBottom(), icon.getX(), icon.getBottom() - 1.5f);
    folder.closeSubPath();

    g.setColour (isHighlighted ? theme.accentLight : theme.textDim);
    g.strokePath (folder, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawLine (icon.getX(), icon.getY() + tabH * 2.2f, icon.getRight(), icon.getY() + tabH * 2.2f, 1.2f);
}

bool performClipDrag (const juce::File& file, juce::Component* source)
{
    if (! file.existsAsFile())
        return false;

    return juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, source);
}

} // namespace vibe
