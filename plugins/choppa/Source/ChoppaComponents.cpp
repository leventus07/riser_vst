#include "ChoppaComponents.h"

namespace choppa
{

//==============================================================================
vibe::Theme choppaTheme()
{
    vibe::Theme t;
    t.background  = juce::Colour (0xff0f0e16);
    t.panel       = juce::Colour (0xff171622);
    t.panelLight  = juce::Colour (0xff211f2f);
    t.outline     = juce::Colour (0xff2f2c40);
    t.accent      = juce::Colour (0xffff4f9a);   // magenta
    t.accentLight = juce::Colour (0xffd18bff);   // violet
    t.cool        = juce::Colour (0xff4f6bff);
    return t;
}

juce::Colour groupColour (int module)
{
    switch (module)
    {
        case rush:  case tape:    return juce::Colour (0xffff6b6b);   // RHYTHM
        case arp:   case octave:  return juce::Colour (0xffb38bff);   // PITCH
        case dirt:  case phone:   return juce::Colour (0xffffb24f);   // COLOR
        case wide:  case pan:     return juce::Colour (0xff4fd8ff);   // STEREO
        default:                  return juce::Colour (0xff9fe8c9);   // SPACE
    }
}

juce::String groupName (int module)
{
    switch (module)
    {
        case rush:  case tape:    return "RHYTHM";
        case arp:   case octave:  return "PITCH";
        case dirt:  case phone:   return "COLOR";
        case wide:  case pan:     return "STEREO";
        default:                  return "SPACE";
    }
}

juce::String moduleName (int module)
{
    static const char* names[numModules] = { "RUSH", "TAPE", "ARP", "OCTAVE", "DIRT", "PHONE", "WIDE", "PAN", "SPACE" };
    return names[juce::jlimit (0, numModules - 1, module)];
}

vibe::Theme themeOf (const juce::Component& c)
{
    if (auto* lf = dynamic_cast<vibe::VibeLookAndFeel*> (&c.getLookAndFeel()))
        return lf->getTheme();

    return choppaTheme();
}

//==============================================================================
ChoppaLook::ChoppaLook (const vibe::Theme& t) : vibe::VibeLookAndFeel (t)
{
    setColour (juce::PopupMenu::backgroundColourId, t.panelLight);
    setColour (juce::PopupMenu::textColourId, t.text);
    setColour (juce::PopupMenu::headerTextColourId, t.textDim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, t.accent.withAlpha (0.85f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextEditor::backgroundColourId, t.background);
    setColour (juce::TextEditor::textColourId, t.text);
    setColour (juce::TextEditor::outlineColourId, t.outline);
    setColour (juce::TextEditor::focusedOutlineColourId, t.accent);
    setColour (juce::TextEditor::highlightColourId, t.accent.withAlpha (0.4f));
    setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
    setColour (juce::CaretComponent::caretColourId, t.accentLight);
}

void ChoppaLook::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                   float startAngle, float endAngle, juce::Slider& slider)
{
    auto* knob = dynamic_cast<SmallKnob*> (&slider);

    if (knob == nullptr)
    {
        vibe::VibeLookAndFeel::drawRotarySlider (g, x, y, width, height, pos, startAngle, endAngle, slider);
        return;
    }

    const auto& th = getTheme();
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto area = bounds.withSizeKeepingCentre (size, size);
    const auto centre = area.getCentre();
    const float ring = juce::jmax (2.5f, size * 0.09f);
    const float radius = size * 0.5f - ring * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto stroke = juce::PathStrokeType (ring, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour (th.outline);
    g.strokePath (track, stroke);

    const float from = knob->bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.02f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (knob->colour);
        g.strokePath (value, stroke);
    }

    const float faceRadius = radius - ring * 1.1f;
    const auto face = juce::Rectangle<float> (faceRadius * 2.0f, faceRadius * 2.0f).withCentre (centre);
    g.setColour (th.panelLight.brighter (slider.isMouseOverOrDragging() ? 0.3f : 0.14f));
    g.fillEllipse (face);

    const auto p0 = centre.getPointOnCircumference (faceRadius * 0.2f, angle);
    const auto p1 = centre.getPointOnCircumference (faceRadius * 0.92f, angle);
    g.setColour (th.text);
    g.drawLine ({ p0, p1 }, 1.8f);
}

void ChoppaLook::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                       bool highlighted, bool down)
{
    const auto& th = getTheme();
    const auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    const float corner = juce::jmin (bounds.getHeight() * 0.5f, 12.0f);
    const bool on = button.getToggleState();

    auto base = on ? button.findColour (juce::TextButton::buttonOnColourId)
                   : button.findColour (juce::TextButton::buttonColourId);

    if (! button.isEnabled())
        base = base.withMultipliedAlpha (0.35f);
    else if (down)
        base = base.brighter (0.2f);
    else if (highlighted)
        base = base.brighter (0.1f);

    if (on)
        g.setGradientFill (juce::ColourGradient (base, bounds.getTopLeft(), base.brighter (0.25f), bounds.getBottomRight(), false));
    else
        g.setColour (base);

    g.fillRoundedRectangle (bounds, corner);
    g.setColour (on ? base.brighter (0.35f).withAlpha (0.6f) : th.outline.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));
    g.drawRoundedRectangle (bounds, corner, 1.0f);
}

void ChoppaLook::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const bool on = button.getToggleState();
    auto colour = button.findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId);

    if (button.isMouseOver() && ! on && button.isEnabled())
        colour = getTheme().text;

    if (! button.isEnabled())
        colour = colour.withMultipliedAlpha (0.4f);

    g.setColour (colour);
    g.setFont (getTextButtonFont (button, button.getHeight()));
    const int pad = button.getHeight() <= 24 ? 3 : 6;
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (pad, 0), juce::Justification::centred, 1, 0.75f);
}

juce::Font ChoppaLook::getTextButtonFont (juce::TextButton& button, int buttonHeight)
{
    if (buttonHeight <= 24)
        return vibe::Theme::font (buttonHeight <= 20 ? 9.5f : 10.5f, true);

    return vibe::VibeLookAndFeel::getTextButtonFont (button, buttonHeight);
}

juce::Font ChoppaLook::getPopupMenuFont()
{
    return vibe::Theme::font (14.0f);
}

//==============================================================================
Segmented::Segmented (juce::RangedAudioParameter& parameter, const juce::StringArray& labels, juce::Colour colour,
                      const juce::StringArray& tooltips, float gapToUse)
    : attachment (parameter, [this] (float value) { show (juce::roundToInt (value)); }, nullptr),
      gap (gapToUse)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (labels[i]));
        b->setTooltip (tooltips[i]);
        b->setColour (juce::TextButton::buttonOnColourId, colour);
        b->onClick = [this, i]
        {
            if (i == current)
            {
                if (onReclick)
                    onReclick (i);
                return;
            }

            attachment.setValueAsCompleteGesture ((float) i);
            show (i);

            if (onClick)
                onClick (i);
        };
        addAndMakeVisible (b);
    }

    attachment.sendInitialUpdate();
}

void Segmented::show (int index)
{
    current = index;

    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == index, juce::dontSendNotification);
}

void Segmented::setOptionEnabled (int index, bool enabled)
{
    if (juce::isPositiveAndBelow (index, buttons.size()))
        buttons[index]->setEnabled (enabled);
}

void Segmented::resized()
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

//==============================================================================
Selector::Selector (juce::RangedAudioParameter& p, const juce::StringArray& l, juce::Colour c)
    : parameter (p), labels (l), colour (c),
      attachment (p, [this] (float value) { current = juce::roundToInt (value); refresh(); }, nullptr)
{
    attachment.sendInitialUpdate();
}

void Selector::refresh()
{
    const auto label = labelFor ? labelFor (current) : labels[current];

    if (label != getButtonText())
        setButtonText (label);

    repaint();
}

void Selector::clicked()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());

    for (int i = 0; i < labels.size(); ++i)
        menu.addItem (i + 1, labelFor ? labelFor (i) : labels[i], true, i == current);

    juce::Component::SafePointer<Selector> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                                                  .withMinimumWidth (getWidth())
                                                  .withStandardItemHeight (22),
                        [safe] (int result)
                        {
                            if (safe == nullptr || result <= 0)
                                return;

                            const int index = result - 1;

                            if (index == safe->current)
                            {
                                if (safe->onReclick)
                                    safe->onReclick (index);
                                return;
                            }

                            safe->attachment.setValueAsCompleteGesture ((float) index);
                            safe->current = index;
                            safe->refresh();

                            if (safe->onChange)
                                safe->onChange (index);
                        });
}

void Selector::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto theme = themeOf (*this);
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const float corner = juce::jmin (b.getHeight() * 0.5f, 12.0f);

    g.setColour (theme.panelLight.brighter (down ? 0.2f : highlighted ? 0.1f : 0.0f));
    g.fillRoundedRectangle (b, corner);
    g.setColour (colour.withAlpha (0.75f));
    g.drawRoundedRectangle (b, corner, 1.0f);

    auto arrow = b.removeFromRight (14.0f);
    const auto c = arrow.getCentre().translated (-2.0f, 0.5f);
    juce::Path tri;
    tri.addTriangle (c.x - 3.0f, c.y - 1.5f, c.x + 3.0f, c.y - 1.5f, c.x, c.y + 2.0f);
    g.setColour (colour);
    g.fillPath (tri);

    g.setColour (highlighted ? theme.text : theme.text.withAlpha (0.9f));
    g.setFont (vibe::Theme::font (getHeight() <= 22 ? 9.5f : 11.0f, true));
    g.drawFittedText (getButtonText(), b.withTrimmedLeft (6.0f).toNearestInt(), juce::Justification::centred, 1, 0.75f);
}

//==============================================================================
SmallKnob::SmallKnob (juce::Colour c, bool isBipolar)
    : juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox), colour (c), bipolar (isBipolar)
{
    setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    setMouseDragSensitivity (160);
    setVelocityBasedMode (false);
    setScrollWheelEnabled (true);
    setColour (juce::Slider::rotarySliderFillColourId, c);
}

//==============================================================================
static juce::String hzText (double hz)
{
    if (hz >= 1000.0)
    {
        auto s = juce::String (hz / 1000.0, 1);
        return (s.endsWith (".0") ? s.dropLastCharacters (2) : s) + "k";
    }

    return juce::String (juce::roundToInt (hz));
}

PhoneBand::PhoneBand (juce::RangedAudioParameter& lo, juce::RangedAudioParameter& hi, juce::Colour c)
    : lowParam (lo), highParam (hi),
      lowAttachment (lo, [this] (float v) { low = v; repaint(); }, nullptr),
      highAttachment (hi, [this] (float v) { high = v; repaint(); }, nullptr),
      colour (c)
{
    lowAttachment.sendInitialUpdate();
    highAttachment.sendInitialUpdate();
    setTooltip ("PHONE band: drag the two dots\n"
                "Only the band between the dots is kept (100 Hz to 10 kHz), lows and highs outside are cut. "
                "Double-click resets to 450 Hz to 2 kHz.");
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

void PhoneBand::paint (juce::Graphics& g)
{
    const auto theme = themeOf (*this);
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const float corner = juce::jmin (b.getHeight() * 0.5f, 12.0f);

    g.setColour (theme.panelLight);
    g.fillRoundedRectangle (b, corner);
    g.setColour (theme.outline);
    g.drawRoundedRectangle (b, corner, 1.0f);

    const auto track = b.reduced (8.0f, 0.0f);
    const float x0 = track.getX() + (float) toX (low) * track.getWidth();
    const float x1 = track.getX() + (float) toX (high) * track.getWidth();
    const float cy = b.getCentreY();

    g.setColour (colour.withAlpha (0.22f));
    g.fillRoundedRectangle (juce::Rectangle<float> (x0, b.getY() + 3.0f, juce::jmax (1.0f, x1 - x0), b.getHeight() - 6.0f), 4.0f);

    for (float x : { x0, x1 })
    {
        g.setColour (colour);
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ x, cy }));
        g.setColour (theme.background);
        g.drawEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ x, cy }), 1.0f);
    }

    // frequency next to each dot: outside the band when there is room, otherwise inside
    const auto font = vibe::Theme::font (9.0f, true);
    g.setFont (font);
    g.setColour (theme.text.withAlpha (0.9f));

    const auto lowText = hzText (low), highText = hzText (high);
    const float lowWidth = juce::GlyphArrangement::getStringWidth (font, lowText) + 1.0f;
    const float highWidth = juce::GlyphArrangement::getStringWidth (font, highText) + 1.0f;
    const float y = b.getY(), h = b.getHeight();

    if (x0 - b.getX() >= lowWidth + 8.0f)
        g.drawText (lowText, juce::Rectangle<float> (x0 - 6.0f - lowWidth, y, lowWidth, h), juce::Justification::centredRight);
    else
        g.drawText (lowText, juce::Rectangle<float> (x0 + 6.0f, y, lowWidth, h), juce::Justification::centredLeft);

    if (b.getRight() - x1 >= highWidth + 8.0f)
        g.drawText (highText, juce::Rectangle<float> (x1 + 6.0f, y, highWidth, h), juce::Justification::centredLeft);
    else
        g.drawText (highText, juce::Rectangle<float> (x1 - 6.0f - highWidth, y, highWidth, h), juce::Justification::centredRight);
}

void PhoneBand::mouseDown (const juce::MouseEvent& e)
{
    const auto track = getLocalBounds().toFloat().reduced (9.0f, 0.0f);
    const double x = (e.position.x - track.getX()) / track.getWidth();
    dragging = std::abs (x - toX (low)) <= std::abs (x - toX (high)) ? 0 : 1;

    // both dots on the same spot: pick the one the mouse moves towards later
    if (std::abs (toX (low) - toX (high)) < 0.02)
        dragging = x < toX (low) ? 0 : 1;

    (dragging == 0 ? lowAttachment : highAttachment).beginGesture();
    mouseDrag (e);
}

void PhoneBand::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;

    const auto track = getLocalBounds().toFloat().reduced (9.0f, 0.0f);
    double hz = toHz ((e.position.x - track.getX()) / track.getWidth());
    constexpr double minRatio = 1.2;   // the band never closes completely

    if (dragging == 0)
    {
        hz = juce::jlimit (100.0, high / minRatio, hz);
        low = hz;
        lowAttachment.setValueAsPartOfGesture ((float) hz);
    }
    else
    {
        hz = juce::jlimit (low * minRatio, 10000.0, hz);
        high = hz;
        highAttachment.setValueAsPartOfGesture ((float) hz);
    }

    repaint();
}

void PhoneBand::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        (dragging == 0 ? lowAttachment : highAttachment).endGesture();

    dragging = -1;
}

void PhoneBand::mouseDoubleClick (const juce::MouseEvent&)
{
    lowAttachment.setValueAsCompleteGesture (450.0f);
    highAttachment.setValueAsCompleteGesture (2000.0f);
}

//==============================================================================
namespace CardTips
{
    static const char* modules[numModules] = {
        "RUSH: the repeats speed up or slow down towards the word\n"
        "FASTER: the repeats move closer together. SLOWER: they spread out. "
        "SCATTER: some repeats drop out or split in two (click SCATTER again for a new pattern).",

        "TAPE: tape stop or tape start\n"
        "STOP slows a repeat down like a tape machine, START spins it up from zero. "
        "Works on the FIRST, the LAST or ALL repeats.",

        "ARP: the repeats play a chord, one note each\n"
        "MIN or MAJ chord, played UP, DOWN or in RANDOM order (click RANDOM again for a new order). "
        "While ARP is on it sets the pitch instead of TONE. KEY is not available yet.",

        "OCTAVE: adds a copy one octave down or up\n"
        "+DRY plays the copy together with the normal repeat, ONLY plays just the copy.",

        "DIRT: saturation\n"
        "DRIVE: warm distortion. CRUSH: bit crusher. STEADY, GROW or FADE sets how it changes over the repeats.",

        "PHONE: telephone filter\n"
        "Drag the two dots to set the band. STEADY, GROW or FADE sets how it changes over the repeats.",

        "WIDE: stereo width\n"
        "WIDE (short delay), CHORUS, FLANGER or PHASER. STEADY, GROW or FADE sets how it changes over the repeats.",

        "PAN: moves the repeats left and right\n"
        "PING-PONG, L-C-R-C, LL-RR or RANDOM (pick RANDOM again for a new pattern). "
        "The movement gets narrower towards the word. The dots show the first repeats.",

        "SPACE: reverb\n"
        "ROOM or HUGE. RISER: a reverse reverb swells up in front of the stutter, into the word or into the first repeat. "
        "GATE: a short reverb on the repeats, cut off on every step."
    };

    static const char* knobs[numModules] = {
        "SPEED: how strongly RUSH bends the timing\nLATE (a little), HALF, DOUBLE (a lot). Double-click resets.",
        "TIME: how much of each repeat the tape effect takes\nDouble-click resets.",
        "NOTES: how many chord notes the arpeggio uses (2, 3 or 4)\nDouble-click resets to 4.",
        "MIX: how loud the octave copy is\nDouble-click resets.",
        "AMOUNT: how much distortion\nDouble-click resets.",
        "MIX: how much of the telephone sound\nDouble-click resets.",
        "DEPTH: how wide or strong the effect is\nDouble-click resets.",
        "WIDTH: how far the repeats move left and right\nDouble-click resets.",
        "MIX: how loud the reverb is\nDouble-click resets."
    };

    static const char* captions[numModules] = { "SPEED", "TIME", "NOTES", "MIX", "AMOUNT", "MIX", "DEPTH", "WIDTH", "MIX" };

    static const juce::StringArray ramp {
        "STEADY: the same on every repeat",
        "GROW: grows towards the word",
        "FADE: strongest on the first repeat, fades towards the word"
    };
}

ModuleCard::ModuleCard (juce::AudioProcessorValueTreeState& s, int m, juce::UndoManager*)
    : state (s), module (m), colour (groupColour (m)), knob (groupColour (m), false)
{
    using namespace Parameters;
    const auto& ids = moduleIds (m);

    onButton.setButtonText (moduleName (m));
    onButton.setClickingTogglesState (true);
    onButton.setColour (juce::TextButton::buttonOnColourId, colour);
    onButton.setTooltip (CardTips::modules[m]);
    onAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ids.on, onButton);
    onButton.onClick = [this]
    {
        if (onMessage && onButton.isMouseOver (true))   // not when a preset or automation changes it
            onMessage ("*" + moduleName (module) + (onButton.getToggleState() ? "* on." : "* off."));
    };
    addAndMakeVisible (onButton);

    knobCaption = CardTips::captions[m];
    knob.setTooltip (CardTips::knobs[m]);
    knobAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, ids.amount, knob);
    if (auto* p = state.getParameter (ids.amount))
        knob.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    knob.onValueChange = [this] { updateKnobText(); };
    addAndMakeVisible (knob);

    auto message = [this] (const juce::String& text)
    {
        if (onMessage)
            onMessage (text);
    };

    switch (m)
    {
        case rush:
        {
            auto* mode = addSegmented ("rushMode", rushChoices, {
                "FASTER: the repeats move closer together towards the word",
                "SLOWER: the repeats spread out towards the word",
                "SCATTER: random gaps and splits. Click again for a new pattern" });
            mode->onClick = [message] (int i) { message ("*RUSH* " + rushChoices[i] + "."); };
            mode->onReclick = [this, message] (int i)
            {
                if (i == (int) RushMode::scatter && onReseed)
                {
                    onReseed ("rushSeed");
                    message ("*SCATTER*: new pattern.");
                }
            };
            row1 = { mode };
            break;
        }

        case tape:
        {
            auto* dir = addSegmented ("tapeDirection", tapeDirChoices, {
                "STOP: the repeat slows down like a tape machine that stops",
                "START: the repeat spins up from zero" });
            auto* scope = addSegmented ("tapeScope", tapeScopeChoices, {
                "FIRST: only the first repeat", "LAST: only the last repeat", "ALL: every repeat" });
            row1 = { dir };
            row2 = { scope };
            break;
        }

        case arp:
        {
            auto* chord = addSegmented ("arpChord", arpChordChoices, {
                "MIN: minor chord (0, 3, 7, 12 semitones)", "MAJ: major chord (0, 4, 7, 12 semitones)",
                "KEY: follow the key of the song (not available yet)" });
            chord->setOptionEnabled ((int) ArpChord::key, false);
            auto* dir = addSegmented ("arpDirection", arpDirChoices, {
                "UP: low to high", "DOWN: high to low", "RANDOM: random order. Click again for a new order" });
            dir->onReclick = [this, message] (int i)
            {
                if (i == (int) ArpDir::random && onReseed)
                {
                    onReseed ("arpSeed");
                    message ("*ARP RANDOM*: new order.");
                }
            };
            row1 = { chord };
            row2 = { dir };
            break;
        }

        case octave:
        {
            auto* dir = addSegmented ("octaveDirection", octaveDirChoices, {
                "DOWN: one octave lower", "UP: one octave higher" });
            auto* blend = addSegmented ("octaveBlend", octaveBlendChoices, {
                "+DRY: the copy plays together with the normal repeat", "ONLY: just the octave copy" });
            row1 = { dir };
            row2 = { blend };
            break;
        }

        case dirt:
        {
            auto* mode = addSegmented ("dirtMode", dirtModeChoices, {
                "DRIVE: warm saturation", "CRUSH: bit crusher, fewer bits" });
            auto* shape = addSegmented ("dirtShape", rampChoices, CardTips::ramp);
            row1 = { mode };
            row2 = { shape };
            break;
        }

        case phone:
        {
            band = std::make_unique<PhoneBand> (param ("phoneLow"), param ("phoneHigh"), colour);
            addAndMakeVisible (*band);
            auto* shape = addSegmented ("phoneShape", rampChoices, CardTips::ramp);
            row1 = { band.get() };
            row2 = { shape };
            break;
        }

        case wide:
        {
            auto* mode = addSelector ("wideMode", wideModeChoices,
                                      "WIDE: short delay between left and right\n"
                                      "CHORUS, FLANGER and PHASER move the sound. Click to choose.");
            auto* shape = addSegmented ("wideShape", rampChoices, CardTips::ramp);
            row1 = { mode };
            row2 = { shape };
            break;
        }

        case pan:
        {
            auto* pattern = addSelector ("panPattern", panChoices,
                                         "PAN pattern: how the repeats move\n"
                                         "PING-PONG: left, right. L-C-R-C: left, centre, right, centre. "
                                         "LL-RR: two left, two right. RANDOM: anywhere (pick it again for a new pattern).");
            pattern->onReclick = [this, message] (int i)
            {
                if (i == (int) PanPattern::random && onReseed)
                {
                    onReseed ("panSeed");
                    message ("*PAN RANDOM*: new pattern.");
                }
            };
            row1 = { pattern };
            break;
        }

        case space:
        {
            auto* size = addSegmented ("spaceSize", spaceSizeChoices, {
                "ROOM: small room, short riser (1/8 to 1 beat)", "HUGE: big hall, long riser (1 beat to 2 bars)" });
            auto* mode = addSegmented ("spaceMode", spaceModeChoices, {
                "RISER: a reverse reverb swells up in front of the stutter",
                "GATE: a reverb on the repeats, cut off on every step" });
            auto* length = addSelector ("riserLength", juce::StringArray { "1", "2", "3", "4" },
                                        "Riser length\nHow long the reverse reverb swells up before it arrives.");
            length->labelFor = [this] (int i)
            {
                auto s2 = current;
                s2.riserLength = i;
                return riserLengthLabel (s2);
            };
            auto* target = addSelector ("riserTarget", riserTargetChoices,
                                        "Where the riser goes\nTO WORD: it swells up into the word. "
                                        "TO FIRST: it swells up into the first repeat.");
            auto* shape = addSelector ("spaceShape", spaceRampChoices,
                                       "SPACE shape: how much reverb every repeat gets\n"
                                       "STEADY, GROW, FADE or LAST ONLY (only the last repeat). With RISER it sets how "
                                       "much of every repeat feeds the riser. TO FIRST only uses the first repeat, so "
                                       "STEADY or FADE give the fullest riser there.");
            row1 = { size, mode };
            riserRow = { length, target };
            gateRow = { shape };
            break;
        }

        default:
            break;
    }

    updateKnobText();
}

ModuleCard::~ModuleCard() = default;

juce::RangedAudioParameter& ModuleCard::param (const char* id)
{
    auto* p = state.getParameter (id);
    jassert (p != nullptr);
    return *p;
}

Segmented* ModuleCard::addSegmented (const char* id, const juce::StringArray& labels, const juce::StringArray& tips)
{
    auto* s = segments.add (new Segmented (param (id), labels, colour, tips, 3.0f));
    addAndMakeVisible (s);
    return s;
}

Selector* ModuleCard::addSelector (const char* id, const juce::StringArray& labels, const juce::String& tip)
{
    auto* s = selectors.add (new Selector (param (id), labels, colour));
    s->setTooltip (tip);
    s->onChange = [this, labels] (int i)
    {
        if (onMessage)
            onMessage ("*" + moduleName (module) + "* " + labels[i] + ".");
    };
    addAndMakeVisible (s);
    return s;
}

void ModuleCard::updateKnobText()
{
    const double v = knob.getValue();
    juce::String text;

    if (module == rush)       text = rushSpeedLabel (v / 100.0);
    else if (module == arp)   text = juce::String (juce::roundToInt (v)) + " NOTES";
    else                      text = juce::String (juce::roundToInt (v)) + " %";

    if (text != knobValue)
    {
        knobValue = text;
        repaint (0, getHeight() - 26, 62, 26);
    }
}

void ModuleCard::refresh (const Settings& settings)
{
    const bool on = settings.on[(size_t) module];
    const bool riser = settings.spaceMode == SpaceMode::riser;
    const bool changedLook = firstRefresh || on != isOn || riser != riserMode || settings.spaceSize != current.spaceSize;
    firstRefresh = false;

    std::vector<double> pans;
    if (module == pan)
    {
        auto s2 = settings;
        s2.on[pan] = true;
        const int n = juce::jlimit (2, 8, repeatCount (settings));
        for (const auto& v : makeRepeatValues (s2, n))
            pans.push_back (v.pan);
    }

    current = settings;

    if (changedLook || pans != panPreview)
    {
        isOn = on;
        riserMode = riser;
        panPreview = std::move (pans);

        const float alpha = isOn ? 1.0f : 0.45f;
        knob.setAlpha (alpha);
        for (auto* s : segments)   s->setAlpha (alpha);
        for (auto* s : selectors)  s->setAlpha (alpha);
        if (band != nullptr)       band->setAlpha (alpha);

        // SPACE: RISER shows length and target in the second row and moves the shape
        // selector up into the header, because the shape also sets the riser level
        for (auto* c : riserRow)   c->setVisible (riserMode);
        for (auto* c : gateRow)    c->setVisible (true);
        resized();

        for (auto* s : selectors)
            s->refresh();

        repaint();
    }
}

void ModuleCard::paint (juce::Graphics& g)
{
    const auto theme = themeOf (*this);
    const auto b = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (theme.panel);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (isOn ? colour.withAlpha (0.55f) : theme.outline);
    g.drawRoundedRectangle (b, 8.0f, 1.0f);

    if (! shapeInHeader())
    {
        g.setColour (colour.withAlpha (isOn ? 0.9f : 0.45f));
        g.setFont (vibe::Theme::font (9.0f, true));
        g.drawText (groupName (module), getWidth() - 96, 7, 86, 16, juce::Justification::centredRight);
    }

    const float textAlpha = isOn ? 1.0f : 0.5f;
    g.setColour (theme.textDim.withMultipliedAlpha (textAlpha));
    g.setFont (vibe::Theme::font (8.5f, true));
    g.drawText (knobCaption, 0, getHeight() - 24, 60, 10, juce::Justification::centred);
    g.setColour (theme.text.withMultipliedAlpha (textAlpha));
    g.setFont (vibe::Theme::font (9.5f, true));
    g.drawFittedText (knobValue, 1, getHeight() - 14, 58, 11, juce::Justification::centred, 1, 0.7f);

    // PAN: where the first repeats go
    if (module == pan && ! panPreview.empty())
    {
        const auto area = juce::Rectangle<float> (60.0f, 58.0f, (float) getWidth() - 70.0f, 20.0f);
        const auto line = area.reduced (14.0f, 0.0f);
        const float cy = area.getCentreY();

        g.setColour (theme.textDim.withMultipliedAlpha (textAlpha));
        g.setFont (vibe::Theme::font (9.0f, true));
        g.drawText ("L", area.withWidth (10.0f), juce::Justification::centred);
        g.drawText ("R", area.withTrimmedLeft (area.getWidth() - 10.0f), juce::Justification::centred);

        g.setColour (theme.outline);
        g.drawHorizontalLine ((int) cy, line.getX(), line.getRight());
        g.fillRect (line.getCentreX() - 0.5f, cy - 4.0f, 1.0f, 8.0f);

        const int n = (int) panPreview.size();
        for (int i = 0; i < n; ++i)
        {
            const float x = line.getCentreX() + (float) panPreview[(size_t) i] * line.getWidth() * 0.5f;
            const float a = 0.35f + 0.65f * (float) i / (float) juce::jmax (1, n - 1);
            g.setColour (colour.withAlpha (a * textAlpha));
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ x, cy }));
        }
    }
}

void ModuleCard::layoutRow (const std::vector<juce::Component*>& row, juce::Rectangle<int> area)
{
    if (row.empty())
        return;

    const int gap = 4;
    const int n = (int) row.size();
    const int w = (area.getWidth() - gap * (n - 1)) / n;

    for (auto* c : row)
    {
        c->setBounds (area.removeFromLeft (w));
        area.removeFromLeft (gap);
    }
}

void ModuleCard::resized()
{
    onButton.setBounds (8, 7, 78, 20);
    knob.setBounds (10, 29, 40, 38);

    const int x = 60, w = getWidth() - x - 8;
    layoutRow (row1, { x, 33, w, 20 });
    layoutRow (row2, { x, 58, w, 20 });
    layoutRow (riserRow, { x, 58, w, 20 });

    if (shapeInHeader())
        layoutRow (gateRow, { getWidth() - 96, 7, 88, 20 });
    else
        layoutRow (gateRow, { x, 58, w, 20 });
}

//==============================================================================
StutterView::StutterView (const vibe::Theme& t) : theme (t)
{
    setTooltip ("RESULT: the finished stutter\n"
                "The lines mark where every repeat starts, the right edge is where the word starts. "
                "Drag it into your DAW.");
}

void StutterView::setClip (std::shared_ptr<const vibe::RenderOutput> newClip)
{
    clip = std::move (newClip);
    peaks.clear();
    maxPeak = 0.0f;

    if (clip != nullptr && clip->audio.getNumSamples() > 0)
    {
        constexpr int buckets = 1600;
        peaks.assign (buckets, 0.0f);
        const int total = clip->audio.getNumSamples();

        for (int ch = 0; ch < clip->audio.getNumChannels(); ++ch)
        {
            const float* d = clip->audio.getReadPointer (ch);

            for (int i = 0; i < total; ++i)
            {
                auto& p = peaks[(size_t) ((juce::int64) i * buckets / total)];
                p = juce::jmax (p, std::abs (d[i]));
            }
        }

        for (auto p : peaks)
            maxPeak = juce::jmax (maxPeak, p);
    }

    setMouseCursor (clip != nullptr ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void StutterView::setLayout (const Layout& l, bool has)
{
    layout = l;
    hasLayout = has;
    repaint();
}

void StutterView::setPlayhead (double p)
{
    if (std::abs (p - playhead) > 1.0e-5)
    {
        playhead = p;
        repaint();
    }
}

void StutterView::setEmptyText (const juce::String& t)
{
    if (t != emptyText)
    {
        emptyText = t;
        repaint();
    }
}

void StutterView::setBusy (bool b)
{
    if (b != busy)
    {
        busy = b;
        repaint();
    }
}

void StutterView::setActiveRepeat (int index)
{
    if (index != activeRepeat)
    {
        activeRepeat = index;
        repaint();
    }
}

juce::Rectangle<float> StutterView::plotArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 0.0f).withTrimmedTop (24.0f).withTrimmedBottom (18.0f);
}

void StutterView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (theme.panel);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (theme.outline);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    g.setColour (theme.textDim);
    g.setFont (vibe::Theme::font (11.0f, true));
    g.drawText (clip != nullptr ? "RESULT  |  drag into your DAW" : "RESULT", 14, 5, 300, 16, juce::Justification::centredLeft);

    if (busy)
    {
        g.setColour (theme.accentLight);
        g.drawText ("rendering ...", getWidth() - 214, 5, 120, 16, juce::Justification::centredRight);
    }

    const auto plot = plotArea();

    if (clip == nullptr || peaks.empty() || clip->sampleRate <= 0.0)
    {
        g.setColour (theme.textDim);
        g.setFont (vibe::Theme::font (14.0f));
        g.drawFittedText (emptyText, plot.toNearestInt(), juce::Justification::centred, 3);
        return;
    }

    const double total = clip->audio.getNumSamples() / clip->sampleRate;
    auto xFor = [&] (double t) { return plot.getX() + (float) (t / total) * plot.getWidth(); };

    if (hasLayout)
    {
        // FIT BEAT: silence in front
        if (layout.pad > 0.0)
        {
            const auto r = juce::Rectangle<float>::leftTopRightBottom (plot.getX(), plot.getY(), xFor (layout.pad), plot.getBottom());
            g.setColour (theme.outline.withAlpha (0.35f));
            g.fillRect (r);

            if (r.getWidth() > 26.0f)
            {
                g.setColour (theme.textDim.withAlpha (0.8f));
                g.setFont (vibe::Theme::font (9.0f, true));
                g.drawText ("FIT", r.withHeight (14.0f), juce::Justification::centred);
            }
        }

        // SPACE riser in front of the first repeat
        if (layout.lead > 0.0)
        {
            const auto r = juce::Rectangle<float>::leftTopRightBottom (xFor (layout.pad), plot.getY(),
                                                                       xFor (layout.pad + layout.lead), plot.getBottom());
            const auto c = groupColour (space);
            g.setGradientFill (juce::ColourGradient (c.withAlpha (0.0f), r.getX(), 0.0f, c.withAlpha (0.22f), r.getRight(), 0.0f, false));
            g.fillRect (r);

            if (r.getWidth() > 40.0f)
            {
                g.setColour (c.withAlpha (0.9f));
                g.setFont (vibe::Theme::font (9.0f, true));
                g.drawText ("RISER", r.withHeight (14.0f), juce::Justification::centred);
            }
        }

        // the repeats
        const int numHits = (int) layout.hits.size();
        float lastLabelX = -100.0f;
        g.setFont (vibe::Theme::font (9.0f, true));

        for (int i = 0; i < numHits; ++i)
        {
            const auto& hit = layout.hits[(size_t) i];
            const float x = xFor (layout.firstHitTime() + hit.time);

            if (hit.index == activeRepeat)
            {
                const float x1 = xFor (layout.firstHitTime() + hit.time + hit.interval);
                g.setColour (theme.accent.withAlpha (0.14f));
                g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x, plot.getY(), x1, plot.getBottom()));
            }

            g.setColour (theme.textDim.withAlpha (0.35f));
            g.fillRect (x - 0.5f, plot.getY(), 1.0f, plot.getHeight());

            if (x - lastLabelX >= 16.0f)
            {
                g.setColour (hit.index == activeRepeat ? theme.accentLight : theme.textDim);
                g.drawText (juce::String (hit.index + 1), juce::Rectangle<float> (x - 1.0f, plot.getBottom() + 2.0f, 22.0f, 14.0f),
                            juce::Justification::centredLeft);
                lastLabelX = x;
            }
        }
    }

    // waveform
    {
        const float mid = plot.getCentreY();
        const float half = plot.getHeight() * 0.5f * 0.94f;
        const float scale = 1.0f / juce::jmax (0.05f, maxPeak);
        const int width = juce::jmax (1, (int) plot.getWidth());
        const int n = (int) peaks.size();

        juce::Path top, bottom;
        std::vector<float> h ((size_t) width);

        for (int px = 0; px < width; ++px)
        {
            const int i0 = px * n / width;
            const int i1 = juce::jmax (i0 + 1, (px + 1) * n / width);
            float v = 0.0f;
            for (int i = i0; i < i1 && i < n; ++i)
                v = juce::jmax (v, peaks[(size_t) i]);
            h[(size_t) px] = juce::jmax (0.5f, v * scale * half);
        }

        juce::Path wave;
        wave.startNewSubPath (plot.getX(), mid);
        for (int px = 0; px < width; ++px)
            wave.lineTo (plot.getX() + (float) px, mid - h[(size_t) px]);
        for (int px = width - 1; px >= 0; --px)
            wave.lineTo (plot.getX() + (float) px, mid + h[(size_t) px]);
        wave.closeSubPath();

        juce::ColourGradient grad (theme.cool, plot.getX(), 0.0f, theme.accentLight, plot.getRight(), 0.0f, false);
        grad.addColour (0.6, theme.accent);
        g.setGradientFill (grad);
        g.fillPath (wave);
    }

    // the word starts at the right edge
    g.setColour (theme.accentLight);
    g.fillRect (plot.getRight() - 1.0f, plot.getY() - 6.0f, 2.0f, plot.getHeight() + 6.0f);
    g.setFont (vibe::Theme::font (9.0f, true));
    g.drawText ("WORD", juce::Rectangle<float> (plot.getRight() - 60.0f, 5.0f, 56.0f, 16.0f), juce::Justification::centredRight);

    if (playhead >= 0.0 && playhead <= 1.0)
    {
        g.setColour (theme.text);
        g.fillRect (plot.getX() + (float) playhead * plot.getWidth() - 0.75f, plot.getY() - 6.0f, 1.5f, plot.getHeight() + 12.0f);
    }
}

void StutterView::mouseDown (const juce::MouseEvent&)
{
    dragStarted = false;
}

void StutterView::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragStarted && clip != nullptr && e.getDistanceFromDragStart() > 6)
    {
        dragStarted = true;

        if (onDragOut)
            onDragOut();
    }
}

//==============================================================================
RepeatBars::RepeatBars (const vibe::Theme& t) : theme (t)
{
    volumes.fill (1.0f);
    setTooltip ("Volume of every repeat\n"
                "Drag the bars up or down (you can paint across several). Click a number to mute that repeat, "
                "double-click a bar to reset it.");
}

void RepeatBars::setState (int newCount, const std::array<float, maxRepeats>& v, const std::array<bool, maxRepeats>& m)
{
    if (newCount != count || v != volumes || m != mutes)
    {
        count = newCount;
        volumes = v;
        mutes = m;
        repaint();
    }
}

void RepeatBars::setActiveRepeat (int index)
{
    if (index != activeRepeat)
    {
        activeRepeat = index;
        repaint();
    }
}

juce::Rectangle<float> RepeatBars::barArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 0.0f).withTrimmedTop (4.0f).withTrimmedBottom (16.0f);
}

juce::Rectangle<float> RepeatBars::numberArea() const
{
    const auto b = getLocalBounds().toFloat().reduced (14.0f, 0.0f);
    return b.withTop (b.getBottom() - 16.0f);
}

int RepeatBars::indexAt (float x) const
{
    if (count <= 0)
        return -1;

    const auto area = barArea();
    return juce::jlimit (0, count - 1, (int) std::floor ((x - area.getX()) / area.getWidth() * (float) count));
}

void RepeatBars::paint (juce::Graphics& g)
{
    const auto area = barArea();
    const auto numbers = numberArea();

    if (count <= 0)
    {
        g.setColour (theme.textDim.withAlpha (0.6f));
        g.setFont (vibe::Theme::font (11.0f));
        g.drawText ("volume of every repeat", area, juce::Justification::centred);
        return;
    }

    const float w = area.getWidth() / (float) count;
    const float pad = w > 8.0f ? juce::jmin (3.0f, w * 0.18f) : 0.5f;
    const int labelEvery = w >= 14.0f ? 1 : w >= 7.0f ? 4 : 8;

    g.setFont (vibe::Theme::font (9.0f, true));

    for (int i = 0; i < count; ++i)
    {
        const auto column = juce::Rectangle<float> (area.getX() + w * (float) i, area.getY(), w, area.getHeight()).reduced (pad, 0.0f);
        const float v = juce::jlimit (0.0f, 1.0f, volumes[(size_t) i]);

        g.setColour (theme.panelLight);
        g.fillRoundedRectangle (column, 2.0f);

        const auto bar = column.withTop (column.getBottom() - column.getHeight() * v);

        if (mutes[(size_t) i])
        {
            g.setColour (theme.outline.brighter (0.2f));
            g.drawRoundedRectangle (bar, 2.0f, 1.0f);
        }
        else
        {
            const auto c = i == activeRepeat ? theme.accentLight : theme.accent;
            g.setGradientFill (juce::ColourGradient (c, 0.0f, column.getY(), c.withAlpha (0.55f), 0.0f, column.getBottom(), false));
            g.fillRoundedRectangle (bar, 2.0f);
        }

        if ((i + 1) % labelEvery == 0 || i == 0 || mutes[(size_t) i])
        {
            const auto r = juce::Rectangle<float> (area.getX() + w * (float) i - 6.0f, numbers.getY(), w + 12.0f, numbers.getHeight());
            g.setColour (mutes[(size_t) i] ? juce::Colour (0xffff5d6c) : theme.textDim);
            g.drawText (mutes[(size_t) i] ? juce::String ("x") : juce::String (i + 1), r, juce::Justification::centred);
        }
    }
}

void RepeatBars::setFromMouse (juce::Point<float> p)
{
    const int index = indexAt (p.x);
    if (index < 0)
        return;

    const auto area = barArea();
    const float value = juce::jlimit (0.0f, 1.0f, 1.0f - (p.y - area.getY()) / area.getHeight());

    // fill the bars between the last and this mouse position when painting quickly
    const int from = lastIndex < 0 ? index : lastIndex;
    const int step = index >= from ? 1 : -1;

    for (int i = from;; i += step)
    {
        const float t = index == from ? 1.0f : (float) (i - from) / (float) (index - from);
        const float v = lastIndex < 0 ? value : lastValue + (value - lastValue) * t;
        volumes[(size_t) i] = v;

        if (onVolume)
            onVolume (i, v);

        if (i == index)
            break;
    }

    lastIndex = index;
    lastValue = value;
    repaint();
}

void RepeatBars::mouseDown (const juce::MouseEvent& e)
{
    if (count <= 0)
        return;

    if (numberArea().contains (e.position))
    {
        const int i = indexAt (e.position.x);
        mutes[(size_t) i] = ! mutes[(size_t) i];

        if (onMute)
            onMute (i, mutes[(size_t) i]);

        repaint();
        return;
    }

    draggingBars = true;
    lastIndex = -1;
    setFromMouse (e.position);
}

void RepeatBars::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingBars)
        setFromMouse (e.position);
}

void RepeatBars::mouseUp (const juce::MouseEvent&)
{
    if (draggingBars && onGestureEnd)
        onGestureEnd();

    draggingBars = false;
    lastIndex = -1;
}

void RepeatBars::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (count <= 0 || ! barArea().contains (e.position))
        return;

    const int i = indexAt (e.position.x);
    volumes[(size_t) i] = 1.0f;

    if (onVolume)
        onVolume (i, 1.0f);

    repaint();
}

//==============================================================================
namespace
{
    struct MatrixRow { const char* name; int module; };
    const MatrixRow matrixRows[] = {
        { "TONE", arp }, { "OCTAVE", octave }, { "PAN", pan }, { "DIRT", dirt },
        { "PHONE", phone }, { "WIDE", wide }, { "SPACE", space }
    };
    constexpr int numMatrixRows = (int) std::size (matrixRows);
    constexpr int numMatrixColumns = 8;
    constexpr float labelWidth = 74.0f, headerHeight = 24.0f;

    juce::String signedNumber (double v)
    {
        if (std::abs (v) < 0.05)
            return "0";

        auto s = juce::String (std::abs (v), 1);
        if (s.endsWith (".0"))
            s = s.dropLastCharacters (2);

        return (v > 0 ? "+" : "-") + s;
    }
}

PatternMatrix::PatternMatrix (const vibe::Theme& t) : theme (t)
{
    setTooltip ("PATTERN: what every module does on each of the first 8 repeats\n"
                "Click a number on top to hear that repeat on its own.");
}

void PatternMatrix::setValues (const Settings& s, int newCount)
{
    auto newValues = makeRepeatValues (s, newCount);
    if (newValues.size() > (size_t) numMatrixColumns)
        newValues.resize ((size_t) numMatrixColumns);

    auto same = [] (const RepeatValues& a, const RepeatValues& b)
    {
        return juce::exactlyEqual (a.tone, b.tone) && juce::exactlyEqual (a.arpNote, b.arpNote)
            && juce::exactlyEqual (a.octave, b.octave) && juce::exactlyEqual (a.octaveMix, b.octaveMix)
            && juce::exactlyEqual (a.pan, b.pan) && juce::exactlyEqual (a.dirt, b.dirt)
            && juce::exactlyEqual (a.phone, b.phone) && juce::exactlyEqual (a.wide, b.wide)
            && juce::exactlyEqual (a.space, b.space);
    };

    bool changed = newCount != count || newValues.size() != values.size() || s.on != settings.on;
    for (size_t i = 0; ! changed && i < values.size(); ++i)
        changed = ! same (values[i], newValues[i]);

    settings = s;

    if (changed)
    {
        values = std::move (newValues);
        count = newCount;
        repaint();
    }
}

void PatternMatrix::setActiveRepeat (int index)
{
    if (index != activeRepeat)
    {
        activeRepeat = index;
        repaint();
    }
}

juce::Rectangle<float> PatternMatrix::cell (int row, int column) const
{
    const auto b = getLocalBounds().toFloat().reduced (8.0f, 6.0f);
    const float cw = (b.getWidth() - labelWidth) / (float) numMatrixColumns;
    const float rh = (b.getHeight() - headerHeight) / (float) numMatrixRows;

    if (row < 0)   // header
        return { b.getX() + labelWidth + cw * (float) column, b.getY(), cw, headerHeight };

    return { b.getX() + labelWidth + cw * (float) column, b.getY() + headerHeight + rh * (float) row, cw, rh };
}

int PatternMatrix::columnAt (juce::Point<float> p) const
{
    for (int c = 0; c < juce::jmin (count, numMatrixColumns); ++c)
    {
        auto r = cell (-1, c);
        r.setBottom (cell (numMatrixRows - 1, c).getBottom());
        if (r.contains (p))
            return c;
    }

    return -1;
}

void PatternMatrix::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (theme.panel);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (theme.outline);
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

    const int shown = juce::jmin (count, numMatrixColumns);

    // header: repeat numbers (click = listen)
    for (int c = 0; c < numMatrixColumns; ++c)
    {
        const auto r = cell (-1, c).reduced (4.0f, 3.0f);
        const bool active = c < shown;
        const bool hot = c == hoverColumn || c == activeRepeat;

        g.setColour (active ? (hot ? theme.accent : theme.panelLight) : theme.panelLight.withAlpha (0.35f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);

        g.setColour (active ? (hot ? juce::Colours::white : theme.text) : theme.textDim.withAlpha (0.35f));
        g.setFont (vibe::Theme::font (10.5f, true));
        g.drawText ((hot && active ? juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xb6 ")) : juce::String())
                        + juce::String (c + 1), r, juce::Justification::centred);
    }

    for (int row = 0; row < numMatrixRows; ++row)
    {
        const auto& def = matrixRows[row];
        const auto colour = groupColour (def.module);
        const bool moduleOn = def.module == arp ? true : settings.on[(size_t) def.module];

        // row label
        auto label = cell (row, 0).withX (b.getX() + 10.0f).withWidth (labelWidth - 6.0f);
        g.setColour (colour.withAlpha (moduleOn ? 1.0f : 0.35f));
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ label.getX() + 4.0f, label.getCentreY() }));
        g.setColour (moduleOn ? theme.text : theme.textDim.withAlpha (0.6f));
        g.setFont (vibe::Theme::font (10.0f, true));
        g.drawText (def.name, label.withTrimmedLeft (12.0f), juce::Justification::centredLeft);

        for (int c = 0; c < numMatrixColumns; ++c)
        {
            const auto r = cell (row, c).reduced (3.0f, 2.5f);

            if (c >= shown)
            {
                g.setColour (theme.outline.withAlpha (0.25f));
                g.drawRoundedRectangle (r, 3.0f, 1.0f);
                continue;
            }

            const auto& v = values[(size_t) c];
            g.setColour (c == activeRepeat || c == hoverColumn ? theme.panelLight.brighter (0.15f) : theme.panelLight);
            g.fillRoundedRectangle (r, 3.0f);

            g.setFont (vibe::Theme::font (9.5f, true));

            switch (def.module)
            {
                case arp:   // TONE (or the arp note)
                {
                    const double st = v.tone + v.arpNote;
                    g.setColour (std::abs (st) < 0.05 ? theme.textDim : (settings.on[arp] ? colour : theme.text));
                    g.drawText (signedNumber (st), r, juce::Justification::centred);
                    break;
                }

                case octave:
                {
                    if (! moduleOn)
                    {
                        g.setColour (theme.textDim.withAlpha (0.4f));
                        g.drawText ("-", r, juce::Justification::centred);
                        break;
                    }

                    g.setColour (colour.withAlpha (0.25f + 0.75f * (float) v.octaveMix));
                    g.drawText (v.octave > 0 ? "+12" : "-12", r, juce::Justification::centred);
                    break;
                }

                case pan:
                {
                    const auto line = r.reduced (6.0f, 0.0f);
                    const float cy = r.getCentreY();
                    g.setColour (theme.outline.brighter (0.2f));
                    g.drawHorizontalLine ((int) cy, line.getX(), line.getRight());
                    g.fillRect (line.getCentreX() - 0.5f, cy - 3.0f, 1.0f, 6.0f);

                    const float x = line.getCentreX() + (float) v.pan * line.getWidth() * 0.5f;
                    g.setColour (moduleOn ? colour : theme.textDim.withAlpha (0.4f));
                    g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ x, cy }));
                    break;
                }

                default:   // DIRT, PHONE, WIDE, SPACE: amount as a bar
                {
                    const double amount = def.module == dirt ? v.dirt : def.module == phone ? v.phone
                                        : def.module == wide ? v.wide : v.space;

                    if (! moduleOn)
                    {
                        g.setColour (theme.textDim.withAlpha (0.4f));
                        g.drawText ("-", r, juce::Justification::centred);
                        break;
                    }

                    const auto inner = r.reduced (3.0f);
                    const auto bar = inner.withTop (inner.getBottom() - inner.getHeight() * (float) juce::jlimit (0.0, 1.0, amount));
                    g.setColour (colour.withAlpha (0.85f));
                    g.fillRoundedRectangle (bar, 2.0f);
                    break;
                }
            }
        }
    }
}

void PatternMatrix::mouseMove (const juce::MouseEvent& e)
{
    const int c = columnAt (e.position);

    if (c != hoverColumn)
    {
        hoverColumn = c;
        setMouseCursor (c >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void PatternMatrix::mouseExit (const juce::MouseEvent&)
{
    if (hoverColumn != -1)
    {
        hoverColumn = -1;
        repaint();
    }
}

void PatternMatrix::mouseUp (const juce::MouseEvent& e)
{
    const int c = columnAt (e.position);

    if (c >= 0 && onAudition)
        onAudition (c);
}

//==============================================================================
IconButton::IconButton (Icon i, const vibe::Theme& t) : juce::Button ({}), icon (i), theme (t) {}

void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool flat = icon == Icon::previous || icon == Icon::next;

    if (! flat)
    {
        g.setColour (theme.panelLight.brighter (down ? 0.2f : highlighted && isEnabled() ? 0.1f : 0.0f));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (theme.outline);
        g.drawRoundedRectangle (b, 6.0f, 1.0f);
    }

    auto colour = isEnabled() ? (highlighted ? theme.text : theme.textDim) : theme.textDim.withAlpha (0.3f);
    if (flat && isEnabled() && highlighted)
        colour = theme.accentLight;

    g.setColour (colour);

    const float s = juce::jmin (b.getWidth(), b.getHeight());
    const auto r = b.withSizeKeepingCentre (s, s).reduced (s * 0.27f);
    const auto stroke = juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    switch (icon)
    {
        case Icon::undo:
        case Icon::redo:
        {
            juce::Path p;
            const float y0 = r.getY() + r.getHeight() * 0.32f;
            p.startNewSubPath (r.getX() + r.getWidth() * 0.12f, y0);
            p.lineTo (r.getX() + r.getWidth() * 0.62f, y0);
            p.cubicTo (r.getRight() + 1.0f, y0, r.getRight() + 1.0f, r.getBottom() - 1.0f,
                       r.getX() + r.getWidth() * 0.55f, r.getBottom() - 1.0f);
            p.lineTo (r.getX() + r.getWidth() * 0.3f, r.getBottom() - 1.0f);

            juce::Path head;
            head.addTriangle (r.getX() - 1.0f, y0, r.getX() + r.getWidth() * 0.3f, y0 - r.getHeight() * 0.26f,
                              r.getX() + r.getWidth() * 0.3f, y0 + r.getHeight() * 0.26f);

            if (icon == Icon::redo)
            {
                const auto flip = juce::AffineTransform::scale (-1.0f, 1.0f, r.getCentreX(), r.getCentreY());
                p.applyTransform (flip);
                head.applyTransform (flip);
            }

            g.strokePath (p, stroke);
            g.fillPath (head);
            break;
        }

        case Icon::dice:
        {
            const auto d = r.expanded (1.5f);
            g.drawRoundedRectangle (d, 3.0f, 1.6f);
            const float dot = d.getWidth() * 0.17f;
            auto pip = [&] (float fx, float fy)
            {
                g.fillEllipse (juce::Rectangle<float> (dot, dot).withCentre ({ d.getX() + d.getWidth() * fx, d.getY() + d.getHeight() * fy }));
            };
            pip (0.28f, 0.28f); pip (0.72f, 0.28f); pip (0.5f, 0.5f); pip (0.28f, 0.72f); pip (0.72f, 0.72f);
            break;
        }

        case Icon::save:
        {
            const auto d = r.expanded (1.0f);
            juce::Path p;
            p.startNewSubPath (d.getX(), d.getY());
            p.lineTo (d.getRight() - d.getWidth() * 0.22f, d.getY());
            p.lineTo (d.getRight(), d.getY() + d.getHeight() * 0.22f);
            p.lineTo (d.getRight(), d.getBottom());
            p.lineTo (d.getX(), d.getBottom());
            p.closeSubPath();
            g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::mitered));
            g.fillRect (d.getX() + d.getWidth() * 0.25f, d.getY() + 1.0f, d.getWidth() * 0.42f, d.getHeight() * 0.28f);
            g.drawRect (juce::Rectangle<float> (d.getX() + d.getWidth() * 0.2f, d.getY() + d.getHeight() * 0.56f,
                                                d.getWidth() * 0.6f, d.getHeight() * 0.44f), 1.2f);
            break;
        }

        case Icon::previous:
        case Icon::next:
        {
            const float dir = icon == Icon::previous ? -1.0f : 1.0f;
            const auto c = r.getCentre();
            const float w = r.getWidth() * 0.28f, h = r.getHeight() * 0.5f;
            juce::Path p;
            p.startNewSubPath (c.x - dir * w, c.y - h);
            p.lineTo (c.x + dir * w, c.y);
            p.lineTo (c.x - dir * w, c.y + h);
            g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            break;
        }
    }
}

//==============================================================================
SaveOverlay::SaveOverlay (const vibe::Theme& t) : theme (t)
{
    nameField.setFont (vibe::Theme::font (15.0f));
    nameField.setJustification (juce::Justification::centredLeft);
    nameField.setIndents (10, 0);
    nameField.setInputRestrictions (40);
    nameField.setTextToShowWhenEmpty ("Preset name", theme.textDim);
    nameField.onReturnKey = [this] { commit(); };
    nameField.onEscapeKey = [this] { setVisible (false); };

    saveButton.setColour (juce::TextButton::buttonColourId, theme.accent);
    saveButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    saveButton.onClick = [this] { commit(); };
    cancelButton.onClick = [this] { setVisible (false); };

    addAndMakeVisible (nameField);
    addAndMakeVisible (saveButton);
    addAndMakeVisible (cancelButton);
}

static juce::Rectangle<int> savePanel (juce::Rectangle<int> bounds)
{
    return bounds.withSizeKeepingCentre (360, 158);
}

void SaveOverlay::open (const juce::String& suggestedName)
{
    nameField.setText (suggestedName, false);
    setVisible (true);
    toFront (true);
    nameField.grabKeyboardFocus();
    nameField.selectAll();
}

void SaveOverlay::commit()
{
    const auto name = nameField.getText().trim();
    if (name.isEmpty())
        return;

    setVisible (false);

    if (onSave)
        onSave (name);
}

void SaveOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.6f));

    const auto panel = savePanel (getLocalBounds()).toFloat();
    g.setColour (theme.panel);
    g.fillRoundedRectangle (panel, 10.0f);
    g.setColour (theme.accent.withAlpha (0.7f));
    g.drawRoundedRectangle (panel, 10.0f, 1.2f);

    g.setColour (theme.text);
    g.setFont (vibe::Theme::font (14.0f, true));
    g.drawText ("SAVE PRESET", panel.withHeight (40.0f).reduced (20.0f, 0.0f), juce::Justification::centredLeft);

    g.setColour (theme.textDim);
    g.setFont (vibe::Theme::font (11.0f));
    g.drawText ("Kept in Documents/RISER/choppa/Presets", panel.withTrimmedTop (82.0f).withHeight (20.0f).reduced (20.0f, 0.0f),
                juce::Justification::centredLeft);
}

void SaveOverlay::resized()
{
    const auto panel = savePanel (getLocalBounds());
    nameField.setBounds (panel.getX() + 20, panel.getY() + 44, panel.getWidth() - 40, 32);
    cancelButton.setBounds (panel.getX() + 20, panel.getBottom() - 46, 110, 30);
    saveButton.setBounds (panel.getRight() - 130, panel.getBottom() - 46, 110, 30);
}

void SaveOverlay::mouseUp (const juce::MouseEvent& e)
{
    if (! savePanel (getLocalBounds()).contains (e.getPosition()))
        setVisible (false);
}

} // namespace choppa
