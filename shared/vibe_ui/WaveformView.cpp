namespace vibe
{

static constexpr int overviewBins = 2048;
static constexpr float curveHeightFraction = 0.82f;

void WaveformView::Overview::build (const juce::AudioBuffer<float>& audio, int start, int length, int bins)
{
    peak.assign ((size_t) bins, 0.0f);
    maxPeak = 0.0f;

    if (length <= 0 || audio.getNumChannels() == 0)
        return;

    for (int b = 0; b < bins; ++b)
    {
        const int s0 = start + (int) ((juce::int64) length * b / bins);
        const int s1 = juce::jmax (s0 + 1, start + (int) ((juce::int64) length * (b + 1) / bins));
        const int n = juce::jmin (s1, audio.getNumSamples()) - s0;
        float m = 0.0f;

        if (n > 0)
            for (int ch = 0; ch < audio.getNumChannels(); ++ch)
                m = juce::jmax (m, audio.getMagnitude (ch, s0, n));

        peak[(size_t) b] = m;
        maxPeak = juce::jmax (maxPeak, m);
    }
}

float WaveformView::Overview::valueAt (double u0, double u1) const
{
    if (peak.empty())
        return 0.0f;

    const int n = (int) peak.size();
    const int b0 = juce::jlimit (0, n - 1, (int) (u0 * n));
    const int b1 = juce::jlimit (b0 + 1, n, (int) std::ceil (u1 * n));
    float m = 0.0f;

    for (int b = b0; b < b1; ++b)
        m = juce::jmax (m, peak[(size_t) b]);

    return m;
}

//==============================================================================
WaveformView::WaveformView (const Theme& t) : theme (t)
{
    setOpaque (false);
}

void WaveformView::setMode (Mode newMode)
{
    if (mode != newMode)
    {
        mode = newMode;
        dragTarget = DragTarget::none;
        repaint();
    }
}

void WaveformView::setClip (std::shared_ptr<const RenderOutput> newClip)
{
    clip = std::move (newClip);

    if (clip != nullptr)
        fxOverview.build (clip->audio, 0, clip->audio.getNumSamples(), overviewBins);
    else
        fxOverview = {};

    repaint();
}

void WaveformView::setTake (TakePtr newTake)
{
    take = std::move (newTake);

    if (take != nullptr)
        rawOverview.build (take->audio, 0, take->getNumSamples(), overviewBins);
    else
        rawOverview = {};

    repaint();
}

void WaveformView::setSelection (Selection s)
{
    if (dragTarget == DragTarget::startHandle || dragTarget == DragTarget::endHandle
        || dragTarget == DragTarget::newSelection)
        return;   // the user is dragging, don't fight them

    if (s != selection)
    {
        selection = s;
        repaint();
    }
}

void WaveformView::setSnapPoints (std::vector<double> starts, std::vector<double> ends)
{
    snapStarts = std::move (starts);
    snapEnds = std::move (ends);
    repaint();
}

void WaveformView::setCurve (double c)
{
    if (dragTarget != DragTarget::curve && std::abs (c - curve) > 1.0e-6)
    {
        curve = c;
        repaint();
    }
}

void WaveformView::setCurveEnabled (bool shouldShow)  { curveEnabled = shouldShow; repaint(); }

void WaveformView::setPlayhead (double p)
{
    if (std::abs (p - playhead) > 1.0e-5)
    {
        playhead = p;
        repaint();
    }
}

void WaveformView::setEmptyText (const juce::String& t)  { if (t != emptyText) { emptyText = t; repaint(); } }
void WaveformView::setTagText (const juce::String& t)    { if (t != tagText)   { tagText = t;   repaint(); } }
void WaveformView::setInfoText (const juce::String& t)   { if (t != infoText)  { infoText = t;  repaint(); } }
void WaveformView::setBusy (bool b)                      { if (b != busy)      { busy = b;      repaint(); } }

//==============================================================================
juce::Rectangle<float> WaveformView::plotArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 26.0f);
}

float WaveformView::xFor (double u) const
{
    const auto a = plotArea();
    return a.getX() + (float) juce::jlimit (0.0, 1.0, u) * a.getWidth();
}

double WaveformView::uFor (float x) const
{
    const auto a = plotArea();
    return juce::jlimit (0.0, 1.0, (double) ((x - a.getX()) / juce::jmax (1.0f, a.getWidth())));
}

float WaveformView::curveY (double u) const
{
    const auto a = plotArea();
    return a.getBottom() - (float) Shaping::buildCurveDisplay (u, curve) * a.getHeight() * curveHeightFraction;
}

juce::Point<float> WaveformView::curveHandle() const
{
    return { xFor (0.5), curveY (0.5) };
}

double WaveformView::minSelectionLength() const
{
    const double seconds = take != nullptr ? take->getLengthSeconds() : 1.0;
    return juce::jlimit (0.002, 0.2, 0.02 / juce::jmax (0.05, seconds));
}

double WaveformView::snap (double u, const std::vector<double>& points, bool allowSnap) const
{
    if (! allowSnap)
        return u;

    double best = u, bestDist = 0.025;
    for (auto p : points)
    {
        const double d = std::abs (p - u);
        if (d < bestDist)
        {
            bestDist = d;
            best = p;
        }
    }

    return best;
}

WaveformView::DragTarget WaveformView::targetAt (juce::Point<float> p) const
{
    if (mode == Mode::raw)
    {
        if (take == nullptr)
            return DragTarget::none;

        const float ds = std::abs (p.x - xFor (selection.start));
        const float de = std::abs (p.x - xFor (selection.end));

        if (juce::jmin (ds, de) <= 9.0f)
            return ds <= de ? DragTarget::startHandle : DragTarget::endHandle;

        return DragTarget::newSelection;
    }

    if (clip == nullptr)
        return DragTarget::none;

    if (curveEnabled && p.getDistanceFrom (curveHandle()) <= 13.0f)
        return DragTarget::curve;

    return DragTarget::dragOut;
}

void WaveformView::updateCursor (DragTarget target)
{
    switch (target)
    {
        case DragTarget::startHandle:
        case DragTarget::endHandle:    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); break;
        case DragTarget::curve:        setMouseCursor (juce::MouseCursor::UpDownResizeCursor); break;
        case DragTarget::dragOut:      setMouseCursor (juce::MouseCursor::DraggingHandCursor); break;
        case DragTarget::newSelection: setMouseCursor (juce::MouseCursor::IBeamCursor); break;
        case DragTarget::none:         setMouseCursor (juce::MouseCursor::NormalCursor); break;
    }
}

//==============================================================================
void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    const auto target = targetAt (e.position);
    if (target != hoverTarget)
    {
        hoverTarget = target;
        updateCursor (target);
        repaint();
    }
}

void WaveformView::mouseExit (const juce::MouseEvent&)
{
    hoverTarget = DragTarget::none;
    updateCursor (DragTarget::none);
    repaint();
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    dragTarget = targetAt (e.position);
    dragOutStarted = false;

    if (dragTarget == DragTarget::newSelection)
        dragAnchor = snap (uFor (e.position.x), snapStarts, ! e.mods.isAltDown());

    if (dragTarget == DragTarget::curve && onCurveGestureStart)
        onCurveGestureStart();
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    const bool allowSnap = ! e.mods.isAltDown();
    const double u = uFor (e.position.x);
    const double minLen = minSelectionLength();

    switch (dragTarget)
    {
        case DragTarget::startHandle:
            selection.start = juce::jlimit (0.0, selection.end - minLen, snap (u, snapStarts, allowSnap));
            break;

        case DragTarget::endHandle:
            selection.end = juce::jlimit (selection.start + minLen, 1.0, snap (u, snapEnds, allowSnap));
            break;

        case DragTarget::newSelection:
        {
            if (e.getDistanceFromDragStart() < 3)
                return;

            if (u >= dragAnchor)
                selection = { dragAnchor, juce::jmax (dragAnchor + minLen, snap (u, snapEnds, allowSnap)) };
            else
                selection = { juce::jmin (dragAnchor - minLen, snap (u, snapStarts, allowSnap)), dragAnchor };

            selection = selection.clamped (minLen);
            break;
        }

        case DragTarget::curve:
        {
            const auto a = plotArea();
            const double height = (a.getBottom() - e.position.y) / (a.getHeight() * curveHeightFraction);
            curve = Shaping::curveFromDisplayHeight (height);
            repaint();

            if (onCurveChange)
                onCurveChange (curve);
            return;
        }

        case DragTarget::dragOut:
            if (! dragOutStarted && e.getDistanceFromDragStart() > 5)
            {
                dragOutStarted = true;
                if (onDragOut)
                    onDragOut();
            }
            return;

        case DragTarget::none:
            return;
    }

    repaint();

    if (onSelectionChange)
        onSelectionChange (selection);
}

void WaveformView::mouseUp (const juce::MouseEvent& e)
{
    if (dragTarget == DragTarget::curve && onCurveGestureEnd)
        onCurveGestureEnd();

    if (dragTarget == DragTarget::newSelection && e.getDistanceFromDragStart() < 3
        && ! e.mouseWasDraggedSinceMouseDown() && onRawClick && e.getNumberOfClicks() == 1)
        onRawClick (uFor (e.position.x));

    dragTarget = DragTarget::none;
}

void WaveformView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (mode == Mode::raw)
    {
        if (take != nullptr && onSelectionReset)
            onSelectionReset();
        return;
    }

    if (clip != nullptr && curveEnabled && e.position.getDistanceFrom (curveHandle()) <= 16.0f)
    {
        curve = 0.0;
        repaint();

        if (onCurveGestureStart) onCurveGestureStart();
        if (onCurveChange)       onCurveChange (0.0);
        if (onCurveGestureEnd)   onCurveGestureEnd();
    }
}

//==============================================================================
void WaveformView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (theme.panel);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (theme.outline);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    const auto area = plotArea();

    // centre line
    g.setColour (theme.outline.withAlpha (0.6f));
    g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight());

    const bool hasContent = mode == Mode::fx ? clip != nullptr : take != nullptr;

    if (! hasContent)
    {
        g.setColour (theme.textDim);
        g.setFont (Theme::font (15.0f));
        g.drawFittedText (emptyText, area.toNearestInt().reduced (20, 0), juce::Justification::centred, 3);
    }
    else if (mode == Mode::fx)
    {
        paintFx (g, area);
    }
    else
    {
        paintRaw (g, area);
    }

    // labels
    g.setFont (Theme::font (12.0f, true));
    g.setColour (theme.textDim);
    g.drawText (tagText, bounds.reduced (14.0f, 6.0f).removeFromTop (16.0f), juce::Justification::centredLeft);
    g.setFont (Theme::font (12.0f));
    g.drawText (infoText, bounds.reduced (14.0f, 6.0f).removeFromBottom (16.0f), juce::Justification::centredRight);

    if (busy && hasContent)
    {
        g.setColour (theme.accentLight.withAlpha (0.8f));
        g.fillEllipse (bounds.getRight() - 20.0f, bounds.getY() + 10.0f, 7.0f, 7.0f);
    }
}

void WaveformView::paintFx (juce::Graphics& g, juce::Rectangle<float> area)
{
    const float scale = fxOverview.maxPeak > 0.0f ? 0.92f / fxOverview.maxPeak : 1.0f;
    const int columns = juce::jmax (2, (int) area.getWidth());
    const float mid = area.getCentreY();
    const float half = area.getHeight() * 0.5f;

    juce::Path shape;
    shape.startNewSubPath (area.getX(), mid);

    for (int c = 0; c <= columns; ++c)
    {
        const double u0 = (double) c / columns, u1 = (double) (c + 1) / columns;
        // square-root scale: the quiet start of the swell stays visible
        const float v = std::sqrt (juce::jmin (1.0f, fxOverview.valueAt (u0, u1) * scale));
        shape.lineTo (area.getX() + (float) c, mid - v * half);
    }

    for (int c = columns; c >= 0; --c)
    {
        const double u0 = (double) c / columns, u1 = (double) (c + 1) / columns;
        const float v = std::sqrt (juce::jmin (1.0f, fxOverview.valueAt (u0, u1) * scale));
        shape.lineTo (area.getX() + (float) c, mid + v * half);
    }

    shape.closeSubPath();

    juce::ColourGradient grad (theme.cool.withAlpha (0.55f), area.getX(), mid,
                               theme.accentLight, area.getRight(), mid, false);
    grad.addColour (0.6, theme.accent.withAlpha (0.9f));
    g.setGradientFill (grad);
    g.fillPath (shape);

    if (curveEnabled)
        paintCurve (g, area);

    if (playhead >= 0.0 && playhead <= 1.0)
    {
        g.setColour (theme.text.withAlpha (0.85f));
        g.fillRect (xFor (playhead) - 0.75f, area.getY() - 8.0f, 1.5f, area.getHeight() + 16.0f);
    }
}

void WaveformView::paintCurve (juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::Path p;
    for (int i = 0; i <= 64; ++i)
    {
        const double u = i / 64.0;
        const juce::Point<float> pt { xFor (u), curveY (u) };
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }

    g.setColour (theme.text.withAlpha (0.45f));
    g.strokePath (p, juce::PathStrokeType (1.3f));

    const auto h = curveHandle();
    const bool active = dragTarget == DragTarget::curve || hoverTarget == DragTarget::curve;
    const float r = active ? 7.5f : 6.0f;

    g.setColour (theme.background);
    g.fillEllipse (h.x - r, h.y - r, r * 2.0f, r * 2.0f);
    g.setColour (active ? theme.accentLight : theme.text.withAlpha (0.85f));
    g.drawEllipse (h.x - r, h.y - r, r * 2.0f, r * 2.0f, 1.6f);
    g.fillEllipse (h.x - 2.0f, h.y - 2.0f, 4.0f, 4.0f);

    juce::ignoreUnused (area);
}

void WaveformView::paintRaw (juce::Graphics& g, juce::Rectangle<float> area)
{
    const float scale = rawOverview.maxPeak > 0.0f ? 0.92f / rawOverview.maxPeak : 1.0f;
    const int columns = juce::jmax (2, (int) area.getWidth());
    const float mid = area.getCentreY();
    const float half = area.getHeight() * 0.5f;
    const float selX0 = xFor (selection.start), selX1 = xFor (selection.end);

    // selected region
    g.setColour (theme.accent.withAlpha (0.08f));
    g.fillRect (juce::Rectangle<float> (selX0, area.getY() - 10.0f, selX1 - selX0, area.getHeight() + 20.0f));

    for (int c = 0; c < columns; ++c)
    {
        const double u0 = (double) c / columns, u1 = (double) (c + 1) / columns;
        const float v = juce::jmax (0.5f / half, juce::jmin (1.0f, rawOverview.valueAt (u0, u1) * scale));
        const float x = area.getX() + (float) c;
        const bool inside = x >= selX0 && x <= selX1;

        g.setColour (inside ? theme.accentLight.withAlpha (0.9f) : theme.raw.withAlpha (0.35f));
        g.fillRect (x, mid - v * half, 1.0f, v * half * 2.0f);
    }

    // snap marks: syllable starts and ends
    g.setColour (theme.accent.withAlpha (0.7f));
    for (auto s : snapStarts) g.fillRect (xFor (s) - 0.75f, area.getBottom() + 8.0f, 1.5f, 7.0f);
    g.setColour (theme.textDim.withAlpha (0.8f));
    for (auto e : snapEnds)   g.fillRect (xFor (e) - 0.75f, area.getBottom() + 8.0f, 1.5f, 7.0f);

    // handles
    for (int i = 0; i < 2; ++i)
    {
        const float x = i == 0 ? selX0 : selX1;
        const auto target = i == 0 ? DragTarget::startHandle : DragTarget::endHandle;
        const bool active = dragTarget == target || hoverTarget == target;
        const auto colour = active ? theme.accentLight : theme.accent;

        g.setColour (colour.withAlpha (active ? 1.0f : 0.8f));
        g.fillRect (x - 0.75f, area.getY() - 8.0f, 1.5f, area.getHeight() + 16.0f);

        const auto grip = juce::Rectangle<float> (12.0f, 30.0f).withCentre ({ x, mid });
        g.setColour (theme.background);
        g.fillRoundedRectangle (grip, 6.0f);
        g.setColour (colour);
        g.drawRoundedRectangle (grip, 6.0f, 1.3f);
        g.fillRect (x - 2.5f, mid - 6.0f, 1.0f, 12.0f);
        g.fillRect (x + 1.5f, mid - 6.0f, 1.0f, 12.0f);
    }

    if (playhead >= 0.0 && playhead <= 1.0)
    {
        const float x = selX0 + (float) playhead * (selX1 - selX0);
        g.setColour (theme.text.withAlpha (0.85f));
        g.fillRect (x - 0.75f, area.getY() - 8.0f, 1.5f, area.getHeight() + 16.0f);
    }
}

} // namespace vibe
