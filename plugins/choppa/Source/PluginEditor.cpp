#include "PluginEditor.h"

namespace choppa
{

using Source = vibe::PreviewPlayer::Source;

namespace Tips
{
    static const char* input =
        "INPUT: recording on or off\n"
        "OPEN: the next thing that plays on this track is recorded (up to 10 s).\n"
        "CLOSED: the current recording is kept. Close it once the stutter sits on the same track.";
    static const char* help = "Quick guide\nHow choppa works, step by step.";
    static const char* undo = "Undo\nGoes back one step (Ctrl+Z). The last 60 changes are kept while the plugin is open.";
    static const char* redo = "Redo\nGoes forward again (Ctrl+Shift+Z).";
    static const char* preset = "PRESET: click for the list\nFactory presets and your own. \"Custom\" means you changed something.";
    static const char* previous = "Previous preset";
    static const char* next = "Next preset";
    static const char* dice = "Dice: a random sound\nSwitches random modules on and sets random amounts. Repeats, rate, BUILD and LENGTH stay.";
    static const char* save = "Save preset\nSaves the current sound under a name of your own.";
    static const char* listen = "LISTEN: play / stop the result";
    static const char* context = "CONTEXT: the result and then the word\nPlays the stutter and then your recording from the syllable on, so you hear the transition.";
    static const char* raw = "RAW: play / stop your whole recording";
    static const char* wave =
        "RECORDING: what you played\n"
        "Click a syllable to pick it. Drag the edges to trim it (they snap to syllables, hold Alt to place them freely). "
        "Double-click resets to the first syllable.";
    static const char* resetBars = "RESET: all repeats back to full volume and unmuted";
    static const char* repeats =
        "REPEATS: how many copies of the syllable\n"
        "From 1 up to 8 (1/2), 16 (1/4), 32 (1/8) or 64 (1/16 and shorter). Drag, scroll or use the arrow keys. "
        "Double-click goes back to 2.";
    static const char* fitBeat =
        "FIT BEAT: clip length in whole beats\n"
        "Adds silence in front, so the START of the clip also sits on the beat grid. The end always sits on the word.";
    static const char* full =
        "FULL: the whole syllable once\n"
        "Plays the complete syllable one time instead of stuttering it on the grid. Turning REPEATS switches it off.";
    static const char* dot = "DOT: dotted, every step 1.5 times as long";
    static const char* trip = "TRIP: triplets, every step 2/3 as long";
    static const char* tone =
        "TONE: pitch of the repeats (-12 to +12 semitones)\n"
        "Down = DEMON, up = ANGEL. It glides back to the natural pitch towards the word. "
        "While ARP is on, ARP sets the pitch. Double-click resets.";
    static const char* build =
        "BUILD: volume over the repeats\n"
        "Right: quiet at first and LOUDER towards the word. Left: QUIETER towards the word. Centre: EVEN. Double-click resets.";
    static const char* length =
        "LENGTH: how long every repeat sounds\n"
        "Below 100 % there are GAPS, 100 % fills ONE STEP, above that the repeats OVERLAP, at 200 % every repeat plays the WHOLE syllable. "
        "Double-click resets.";
    static const char* sound = "SOUND: the 9 effect modules\nClick a module name to switch it on or off.";
    static const char* pattern = "PATTERN: what happens on every repeat\nAnd TONE MODE: how TONE and ARP change the pitch.";
    static const char* drag = "Drag the result into your DAW\nPut the END of the clip exactly on the START of the word.";
    static const char* folder = "Open folder\nAll exported clips are kept in Documents/RISER/choppa.";

    static const juce::StringArray grid {
        "1/2: one repeat every half note", "1/4: one repeat every beat", "1/8: one repeat every eighth note",
        "1/16: one repeat every sixteenth note", "1/32: very fast", "1/64: fastest, turns into a buzz"
    };

    static const juce::StringArray toneMode {
        "PITCH: the pitch moves, the voice character stays (natural)",
        "FORMANT: only the voice character moves (darker / brighter), the pitch stays",
        "BOTH: pitch and character move together, like speeding up a tape"
    };
}

static juce::String compactNumber (double value)
{
    auto s = juce::String (value, 1);
    return s.endsWith (".0") ? s.dropLastCharacters (2) : s;
}

static juce::String signedText (double value, int decimals)
{
    if (std::abs (value) < 0.001)
        return "0";

    auto s = juce::String (std::abs (value), decimals);
    if (decimals > 0 && s.endsWith (".0"))
        s = s.dropLastCharacters (2);

    return (value > 0 ? "+" : "-") + s;
}

static bool sameLayout (const Layout& a, const Layout& b)
{
    if (a.hits.size() != b.hits.size()
        || ! juce::approximatelyEqual (a.total, b.total) || ! juce::approximatelyEqual (a.pad, b.pad)
        || ! juce::approximatelyEqual (a.lead, b.lead))
        return false;

    for (size_t i = 0; i < a.hits.size(); ++i)
        if (a.hits[i].index != b.hits[i].index || ! juce::approximatelyEqual (a.hits[i].time, b.hits[i].time))
            return false;

    return true;
}

//==============================================================================
ChoppaEditor::ChoppaEditor (ChoppaProcessor& p)
    : AudioProcessorEditor (p), audioProcessor (p), session (p.getSession())
{
    setLookAndFeel (&lookAndFeel);
    auto& params = audioProcessor.getParameters();
    addAndMakeVisible (content);

    // --- header ------------------------------------------------------------------------
    inputButton.setTooltip (Tips::input);
    inputButton.onClick = [this]
    {
        auto& capture = session.getCapture();
        capture.setInputOpen (! capture.isInputOpen());
        statusBar.flashMessage (capture.isInputOpen()
            ? "*INPUT OPEN*: the next thing that plays on this track is recorded (up to 10 s)."
            : "*INPUT CLOSED*: the recording is kept.");
    };

    helpButton.setTooltip (Tips::help);
    helpButton.onClick = [this]
    {
        helpOverlay->setVisible (true);
        helpOverlay->toFront (true);
        helpOverlay->grabKeyboardFocus();
    };

    undoButton.setTooltip (Tips::undo);
    undoButton.onClick = [this] { undo(); };
    redoButton.setTooltip (Tips::redo);
    redoButton.onClick = [this] { redo(); };

    presetButton.setTooltip (Tips::preset);
    presetButton.onClick = [this] { showPresetMenu(); };
    previousButton.setTooltip (Tips::previous);
    previousButton.onClick = [this] { stepPreset (-1); };
    nextButton.setTooltip (Tips::next);
    nextButton.onClick = [this] { stepPreset (1); };

    diceButton.setTooltip (Tips::dice);
    diceButton.onClick = [this]
    {
        audioProcessor.randomise();
        statusBar.flashMessage ("*Dice*: a new random sound. Undo goes back.");
    };

    saveButton.setTooltip (Tips::save);
    saveButton.onClick = [this]
    {
        const auto name = audioProcessor.getPresetDisplayName();
        saveOverlay.open (name == "Custom" ? juce::String ("My preset") : name);
    };

    saveOverlay.onSave = [this] (const juce::String& name)
    {
        if (audioProcessor.saveUserPreset (name))
            statusBar.flashMessage ("Saved preset *" + name + "*.");
        else
            statusBar.flashMessage ("Could not save the preset in " + audioProcessor.getUserPresetFolder().getFullPathName(), 6000);
    };

    // --- listen ------------------------------------------------------------------------
    listenButton.setTooltip (Tips::listen);
    listenButton.onClick = [this]
    {
        customPlay = CustomPlay::none;
        session.listen (Source::fx);
    };
    contextButton.setTooltip (Tips::context);
    contextButton.onClick = [this] { playContext(); };
    rawButton.setTooltip (Tips::raw);
    rawButton.onClick = [this] { playRaw(); };

    // --- recording ---------------------------------------------------------------------
    wave.setMode (vibe::WaveformView::Mode::raw);
    wave.setTagText ("RECORDING  |  click a syllable, drag the edges to trim");
    wave.setTooltip (Tips::wave);
    wave.onSelectionChange = [this] (vibe::Selection s) { session.setSelection (s); };
    wave.onSelectionReset = [this]
    {
        session.resetSelection();
        statusBar.flashMessage ("Selection reset to the first syllable.");
    };
    wave.onRawClick = [this] (double position) { selectSyllableAt (position); };

    // --- result ------------------------------------------------------------------------
    stutter.onDragOut = [this] { startClipDrag(); };

    bars.onVolume = [this] (int i, float v) { audioProcessor.setRepeatVolume (i, v); };
    bars.onMute = [this] (int i, bool m)
    {
        audioProcessor.setRepeatMuted (i, m);
        statusBar.flashMessage ("Repeat " + juce::String (i + 1) + (m ? " *muted*." : " back on."));
    };
    resetBarsButton.setTooltip (Tips::resetBars);
    resetBarsButton.onClick = [this]
    {
        audioProcessor.resetRepeatLevels();
        statusBar.flashMessage ("All repeats back to full volume.");
    };

    // --- left panel --------------------------------------------------------------------
    repeatsKnob.setTooltip (Tips::repeats);
    repeatsKnob.keyboardStep = 1.0;
    repeatsKnob.setRange (1.0, 32.0, 1.0);
    repeatsKnob.setMouseDragSensitivity (260);
    repeatsKnob.setDoubleClickReturnValue (true, 2.0);
    repeatsKnob.getCentreText = [this] (double v) -> std::pair<juce::String, juce::String>
    {
        if (shown.full)
            return { "FULL", "WHOLE SYLLABLE" };

        return { juce::String (juce::roundToInt (v)) + "x", Parameters::gridChoices[shown.grid]
                     + (shown.timing == Timing::dotted ? " DOT" : shown.timing == Timing::triplet ? " TRIP" : "") };
    };
    repeatsAttachment = std::make_unique<juce::ParameterAttachment> (
        *params.getParameter ("repeats"),
        [this] (float v) { repeatsKnob.setValue (v, juce::dontSendNotification); },
        nullptr);
    repeatsKnob.onDragStart = [this]
    {
        repeatsAttachment->beginGesture();
        repeatsDragging = true;
    };
    repeatsKnob.onDragEnd = [this]
    {
        repeatsAttachment->endGesture();
        repeatsDragging = false;
    };
    repeatsKnob.onValueChange = [this]
    {
        const auto v = (float) repeatsKnob.getValue();

        if (shown.full)
        {
            setParameter ("full", 0.0f);
            shown.full = false;
        }

        if (repeatsDragging)
            repeatsAttachment->setValueAsPartOfGesture (v);
        else
            repeatsAttachment->setValueAsCompleteGesture (v);
    };
    repeatsAttachment->sendInitialUpdate();

    fitBeatButton.setTooltip (Tips::fitBeat);
    fitBeatButton.setClickingTogglesState (true);
    fitBeatAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (params, "fitBeat", fitBeatButton);
    fitBeatButton.onClick = [this]
    {
        if (fitBeatButton.isMouseOver (true))   // not when a preset or automation changes it
            statusBar.flashMessage (fitBeatButton.getToggleState() ? "*FIT BEAT* on: the clip is a whole number of beats."
                                                               : "*FIT BEAT* off: the clip starts on the first repeat.");
    };

    fullButton.setTooltip (Tips::full);
    fullButton.setClickingTogglesState (true);
    fullAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (params, "full", fullButton);
    fullButton.onClick = [this]
    {
        if (fullButton.isMouseOver (true))
            statusBar.flashMessage (fullButton.getToggleState() ? "*FULL*: the whole syllable plays once." : "*FULL* off: back to the stutter.");
    };

    gridButtons = std::make_unique<Segmented> (*params.getParameter ("grid"), Parameters::gridChoices, theme.accent, Tips::grid, 4.0f);
    gridButtons->onClick = [this] (int i)
    {
        if (shown.full)
            setParameter ("full", 0.0f);

        statusBar.flashMessage ("*" + Parameters::gridChoices[i] + "*: " + Tips::grid[i].fromFirstOccurrenceOf (": ", false, false) + ".");
    };

    dotButton.setTooltip (Tips::dot);
    dotButton.setColour (juce::TextButton::buttonOnColourId, theme.accent);
    dotButton.onClick = [this]
    {
        setParameter ("timing", shown.timing == Timing::dotted ? (float) Timing::straight : (float) Timing::dotted);
    };
    tripButton.setTooltip (Tips::trip);
    tripButton.setColour (juce::TextButton::buttonOnColourId, theme.accent);
    tripButton.onClick = [this]
    {
        setParameter ("timing", shown.timing == Timing::triplet ? (float) Timing::straight : (float) Timing::triplet);
    };

    auto attachKnob = [&params] (SmallKnob& knob, const char* id, const char* tip)
    {
        knob.setTooltip (tip);
        auto attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (params, id, knob);
        if (auto* param = params.getParameter (id))
            knob.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        return attachment;
    };

    toneAttachment   = attachKnob (toneKnob, "tone", Tips::tone);
    buildAttachment  = attachKnob (buildKnob, "build", Tips::build);
    lengthAttachment = attachKnob (lengthKnob, "length", Tips::length);

    // --- right panel -------------------------------------------------------------------
    soundTab.setTooltip (Tips::sound);
    soundTab.onClick = [this] { showSoundTab (true); };
    patternTab.setTooltip (Tips::pattern);
    patternTab.onClick = [this] { showSoundTab (false); };

    for (int m = 0; m < numModules; ++m)
    {
        auto* card = cards.add (new ModuleCard (params, m));
        card->onMessage = [this] (const juce::String& text) { statusBar.flashMessage (text); };
        card->onReseed = [this] (const char* id) { setParameter (id, (float) random.nextInt (1000)); };
        content.addAndMakeVisible (card);
    }

    toneModeButtons = std::make_unique<Segmented> (*params.getParameter ("toneMode"), Parameters::toneModeChoices,
                                                   juce::Colour (0xffb38bff), Tips::toneMode, 4.0f);
    toneModeButtons->onClick = [this] (int i)
    {
        statusBar.flashMessage ("*TONE MODE " + Parameters::toneModeChoices[i] + "*: "
                                + Tips::toneMode[i].fromFirstOccurrenceOf (": ", false, false) + ".");
    };

    matrix.onAudition = [this] (int repeat) { audition (repeat); };

    // --- bottom ------------------------------------------------------------------------
    dragStrip.setTooltip (Tips::drag);
    dragStrip.onStartDrag = [this] { startClipDrag(); };
    folderButton.setTooltip (Tips::folder);
    folderButton.onClick = [this] { session.getRendersFolder().startAsProcess(); };

    // ids make the controls findable for the screenshot tool
    helpButton.setComponentID ("help");
    soundTab.setComponentID ("soundTab");
    patternTab.setComponentID ("patternTab");

    for (auto* c : std::initializer_list<juce::Component*> {
             &inputButton, &helpButton, &undoButton, &redoButton, &previousButton, &presetButton, &nextButton,
             &diceButton, &saveButton, &listenButton, &contextButton, &rawButton, &wave, &stutter, &bars,
             &resetBarsButton, &repeatsKnob, &fitBeatButton, &fullButton, gridButtons.get(), &dotButton,
             &tripButton, &toneKnob, &buildKnob, &lengthKnob, &soundTab, &patternTab, &dragStrip, &folderButton,
             &statusBar })
        content.addAndMakeVisible (c);

    content.addChildComponent (*toneModeButtons);
    content.addChildComponent (matrix);

    helpOverlay = std::make_unique<vibe::HelpOverlay> (
        theme, "RISER - choppa  |  quick guide",
        juce::StringArray {
            "Put choppa on the vocal track as an effect. INPUT must say OPEN.",
            "Play the word in your DAW. choppa records it (up to 10 s) and builds the stutter right away. "
            "You can also drop an audio file onto the plugin.",
            "RECORDING: click the syllable you want to repeat. Drag the edges to trim it "
            "(they snap to syllables, hold Alt to place them freely). Double-click resets.",
            "Set REPEATS and the rate (1/2 to 1/64, DOT, TRIP). TONE, BUILD and LENGTH shape every repeat, "
            "the bars under the result set the volume of each repeat (click a number to mute it).",
            "SOUND: click a module name to switch it on. PATTERN shows what happens on every repeat (click a number to hear it). "
            "Presets, the dice and saving are at the top.",
            "Drag the result into your DAW (DRAG RESULT or the waveform). Put the END of the clip on the START of the word. "
            "Then set INPUT to CLOSED."
        },
        "Exported clips are kept in Documents/RISER/choppa.   Click anywhere to close.");
    content.addChildComponent (*helpOverlay);
    content.addChildComponent (saveOverlay);

    content.addMouseListener (&hoverHelp, true);

    showSoundTab (true);
    setWantsKeyboardFocus (true);

    setResizable (true, true);
    setResizeLimits (designWidth * 3 / 5, designHeight * 3 / 5, designWidth * 8 / 5, designHeight * 8 / 5);
    if (auto* sizeLimits = getConstrainer())
        sizeLimits->setFixedAspectRatio ((double) designWidth / designHeight);
    setSize (designWidth * 9 / 10, designHeight * 9 / 10);

    timerCallback();
    startTimerHz (30);
}

ChoppaEditor::~ChoppaEditor()
{
    stopTimer();
    content.removeMouseListener (&hoverHelp);
    setLookAndFeel (nullptr);
}

//==============================================================================
void ChoppaEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme.background);
}

void ChoppaEditor::resized()
{
    const float scale = (float) getWidth() / (float) designWidth;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, designWidth, designHeight);
}

void ChoppaEditor::layoutContent()
{
    // header
    undoButton.setBounds (318, 14, 30, 28);
    redoButton.setBounds (352, 14, 30, 28);
    previousButton.setBounds (396, 14, 26, 28);
    presetButton.setBounds (424, 14, 200, 28);
    nextButton.setBounds (626, 14, 26, 28);
    diceButton.setBounds (660, 14, 30, 28);
    saveButton.setBounds (694, 14, 30, 28);
    helpButton.setBounds (790, 14, 30, 28);
    inputButton.setBounds (830, 14, 154, 28);

    // listen + displays
    listenButton.setBounds (16, 56, 92, 24);
    contextButton.setBounds (114, 56, 92, 24);
    rawButton.setBounds (212, 56, 92, 24);
    wave.setBounds (16, 86, 968, 100);
    stutter.setBounds (16, 192, 968, 132);
    bars.setBounds (16, 328, 912, 44);
    resetBarsButton.setBounds (934, 336, 50, 22);

    // left panel
    repeatsKnob.setBounds (22, 386, 148, 148);
    fitBeatButton.setBounds (180, 472, 140, 26);
    fullButton.setBounds (180, 504, 140, 26);
    gridButtons->setBounds (24, 570, 300, 26);
    dotButton.setBounds (24, 602, 147, 24);
    tripButton.setBounds (177, 602, 147, 24);
    toneKnob.setBounds (24, 640, 44, 44);
    buildKnob.setBounds (128, 640, 44, 44);
    lengthKnob.setBounds (232, 640, 44, 44);

    // right panel
    soundTab.setBounds (352, 388, 96, 24);
    patternTab.setBounds (452, 388, 96, 24);
    toneModeButtons->setBounds (680, 388, 296, 24);

    for (int i = 0; i < cards.size(); ++i)
        cards[i]->setBounds (352 + (i % 3) * 211, 418 + (i / 3) * 97, 202, 90);

    matrix.setBounds (352, 418, 624, 284);

    // bottom
    dragStrip.setBounds (16, 716, 912, 36);
    folderButton.setBounds (934, 716, 50, 36);
    statusBar.setBounds (16, 754, 760, 22);

    helpOverlay->setBounds (content.getLocalBounds());
    saveOverlay.setBounds (content.getLocalBounds());
}

void ChoppaEditor::paintContent (juce::Graphics& g)
{
    g.fillAll (theme.background);

    // header
    g.setColour (theme.textDim);
    g.setFont (vibe::Theme::font (12.0f, true));
    g.drawText ("R I S E R", 20, 10, 200, 14, juce::Justification::centredLeft);

    g.setGradientFill (juce::ColourGradient (theme.accent, 20.0f, 0.0f, theme.accentLight, 130.0f, 0.0f, false));
    g.setFont (vibe::Theme::font (26.0f, true));
    g.drawText ("choppa", 18, 22, 200, 28, juce::Justification::centredLeft);

    g.setColour (theme.textDim);
    g.setFont (vibe::Theme::font (12.0f));
    g.drawText ("syllable stutter riser", 122, 30, 190, 18, juce::Justification::centredLeft);

    // recording / take info on the listen row
    if (recording)
    {
        g.setColour (juce::Colour (0xffff4d5e));
        g.fillEllipse (842.0f, 63.0f, 10.0f, 10.0f);
        g.setFont (vibe::Theme::font (13.0f, true));
        g.drawText ("REC " + juce::String (recordingSeconds, 1) + " s", 858, 58, 126, 20, juce::Justification::centredLeft);
    }
    else if (auto take = session.getTake())
    {
        g.setColour (theme.textDim);
        g.setFont (vibe::Theme::font (12.0f));
        g.drawText ("recording " + juce::String (take->getLengthSeconds(), 1) + " s   |   syllable "
                        + juce::String (syllableSeconds(), 2) + " s",
                    584, 58, 400, 20, juce::Justification::centredRight);
    }

    // panels
    g.setColour (theme.panel.withAlpha (0.6f));
    g.fillRoundedRectangle (16.0f, 380.0f, 316.0f, 328.0f, 10.0f);
    g.fillRoundedRectangle (344.0f, 380.0f, 640.0f, 328.0f, 10.0f);
    g.setColour (theme.outline);
    g.drawRoundedRectangle (16.5f, 380.5f, 315.0f, 327.0f, 10.0f, 1.0f);
    g.drawRoundedRectangle (344.5f, 380.5f, 639.0f, 327.0f, 10.0f, 1.0f);

    // left panel: repeats + clip length
    g.setColour (theme.textDim);
    g.setFont (vibe::Theme::font (11.5f, true));
    g.drawText ("REPEATS", 22, 532, 148, 16, juce::Justification::centred);
    g.drawText ("CLIP", 182, 398, 140, 14, juce::Justification::centredLeft);
    g.drawText ("RATE", 26, 554, 120, 14, juce::Justification::centredLeft);

    const bool hasTake = session.getTake() != nullptr;
    g.setColour (hasTake ? theme.text : theme.textDim);
    g.setFont (vibe::Theme::font (24.0f, true));
    g.drawText (hasTake ? juce::String (layout.total, 2) + " s" : juce::String ("-.-- s"), 180, 414, 144, 28,
                juce::Justification::centredLeft);
    g.setColour (theme.accentLight);
    g.setFont (vibe::Theme::font (12.5f, true));
    g.drawText (hasTake ? clipLengthLabel (layout) : juce::String ("NO RECORDING"), 182, 442, 142, 18, juce::Justification::centredLeft);

    // left panel: TONE / BUILD / LENGTH
    const double bpm = session.getBpm();
    const double syllable = syllableSeconds();

    struct KnobText { int x; const char* caption; juce::String value, label; };
    const KnobText texts[] = {
        { 70,  "TONE",   shown.on[arp] ? juce::String ("ARP") : signedText (shown.tone, 1) + " st", toneLabel (shown) },
        { 174, "BUILD",  signedText (shown.build * 100.0, 0), buildLabel (shown.build) },
        { 278, "LENGTH", juce::String (juce::roundToInt (shown.length * 100.0)) + " %", lengthLabel (shown, bpm, syllable) }
    };

    for (const auto& t : texts)
    {
        g.setColour (theme.textDim);
        g.setFont (vibe::Theme::font (9.5f, true));
        g.drawText (t.caption, t.x, 642, 56, 12, juce::Justification::centredLeft);
        g.setColour (theme.text);
        g.setFont (vibe::Theme::font (12.5f, true));
        g.drawText (t.value, t.x, 655, 56, 15, juce::Justification::centredLeft);
        g.setColour (theme.accentLight);
        g.setFont (vibe::Theme::font (9.0f, true));
        g.drawFittedText (t.label, t.x, 671, 54, 12, juce::Justification::centredLeft, 1, 0.7f);
    }

    // right panel
    if (! soundTabShown)
    {
        g.setColour (theme.textDim);
        g.setFont (vibe::Theme::font (11.5f, true));
        g.drawText ("TONE MODE", 584, 392, 90, 16, juce::Justification::centredRight);
    }

    // footer
    g.setColour (theme.textDim.withAlpha (0.7f));
    g.setFont (vibe::Theme::font (11.0f));
    g.drawText ("v" + juce::String (ChoppaProcessor::version) + "  |  " + compactNumber (bpm) + " BPM  |  "
                    + (session.hasHostTempo() ? "host tempo" : "no host tempo yet"),
                780, 754, 204, 22, juce::Justification::centredRight);
}

//==============================================================================
void ChoppaEditor::showSoundTab (bool sound)
{
    soundTabShown = sound;
    soundTab.setToggleState (sound, juce::dontSendNotification);
    patternTab.setToggleState (! sound, juce::dontSendNotification);

    for (auto* card : cards)
        card->setVisible (sound);

    matrix.setVisible (! sound);
    toneModeButtons->setVisible (! sound);
    content.repaint (344, 380, 640, 40);
}

void ChoppaEditor::setParameter (const char* id, float value)
{
    if (auto* p = audioProcessor.getParameters().getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

double ChoppaEditor::syllableSeconds() const
{
    const auto take = session.getTake();
    if (take == nullptr || take->isEmpty())
        return 0.2;

    return Renderer::syllableRange (*take, session.getSelection()).getLength() / take->sampleRate;
}

//==============================================================================
void ChoppaEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&lookAndFeel);

    const auto current = audioProcessor.getPresetDisplayName();
    const auto& factory = factoryPresets();
    const auto user = audioProcessor.getUserPresetNames();

    menu.addSectionHeader ("FACTORY");
    for (int i = 0; i < (int) factory.size(); ++i)
        menu.addItem (1 + i, factory[(size_t) i].name, true, current == factory[(size_t) i].name);

    if (! user.isEmpty())
    {
        menu.addSectionHeader ("YOUR PRESETS");
        for (int i = 0; i < user.size(); ++i)
            menu.addItem (100 + i, user[i], true, current == user[i]);
    }

    menu.addSeparator();
    menu.addItem (1000, "Save current sound ...");
    menu.addItem (1001, "Open preset folder");

    juce::Component::SafePointer<ChoppaEditor> safe (this);
    const int numFactory = (int) factory.size();

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton)
                                                  .withMinimumWidth (presetButton.getWidth())
                                                  .withStandardItemHeight (24),
                        [safe, numFactory] (int result)
                        {
                            if (safe == nullptr || result <= 0)
                                return;

                            if (result == 1000)
                                safe->saveButton.triggerClick();
                            else if (result == 1001)
                            {
                                auto folder = safe->audioProcessor.getUserPresetFolder();
                                folder.createDirectory();
                                folder.startAsProcess();
                            }
                            else if (result >= 100)
                                safe->loadPresetAt (numFactory + result - 100);
                            else
                                safe->loadPresetAt (result - 1);
                        });
}

void ChoppaEditor::loadPresetAt (int listIndex)
{
    const auto& factory = factoryPresets();
    const int numFactory = (int) factory.size();

    if (listIndex < numFactory)
    {
        audioProcessor.loadFactoryPreset (listIndex);
        const auto& preset = factory[(size_t) listIndex];
        statusBar.flashMessage ("*" + juce::String (preset.name) + "*: " + preset.description, 5000);
        return;
    }

    const auto user = audioProcessor.getUserPresetNames();
    const auto name = user[listIndex - numFactory];

    if (name.isNotEmpty() && audioProcessor.loadUserPreset (name))
        statusBar.flashMessage ("Loaded your preset *" + name + "*.");
    else
        statusBar.flashMessage ("Could not load the preset " + name + ".");
}

void ChoppaEditor::stepPreset (int delta)
{
    const auto& factory = factoryPresets();
    const auto user = audioProcessor.getUserPresetNames();
    const int total = (int) factory.size() + user.size();
    const auto current = audioProcessor.getPresetDisplayName();

    int index = -1;
    for (int i = 0; i < (int) factory.size(); ++i)
        if (current == factory[(size_t) i].name)
            index = i;

    if (index < 0 && user.contains (current))
        index = (int) factory.size() + user.indexOf (current);

    if (index < 0)
        index = delta > 0 ? -1 : 0;

    loadPresetAt ((index + delta + total) % total);
}

void ChoppaEditor::undo()
{
    if (auto s = audioProcessor.getUndoHistory().undo (audioProcessor.getSettings()))
    {
        audioProcessor.applySettings (*s, true);
        statusBar.flashMessage ("*Undo*.");
    }
}

void ChoppaEditor::redo()
{
    if (auto s = audioProcessor.getUndoHistory().redo (audioProcessor.getSettings()))
    {
        audioProcessor.applySettings (*s, true);
        statusBar.flashMessage ("*Redo*.");
    }
}

bool ChoppaEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();

    if (mods.isCommandDown() && (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z'))
    {
        if (mods.isShiftDown()) redo(); else undo();
        return true;
    }

    if (mods.isCommandDown() && (key.getKeyCode() == 'Y' || key.getKeyCode() == 'y'))
    {
        redo();
        return true;
    }

    return false;
}

//==============================================================================
void ChoppaEditor::playCustom (std::unique_ptr<juce::AudioBuffer<float>> buffer, double sampleRate, CustomPlay kind)
{
    customPlay = kind;
    customStartTicks = 15;   // the audio thread starts it with its next block (half a second at most)
    session.playBuffer (std::move (buffer), sampleRate);
}

void ChoppaEditor::playContext()
{
    auto& preview = session.getPreview();

    if (customPlay == CustomPlay::context)
    {
        preview.stop();
        customPlay = CustomPlay::none;
        return;
    }

    const auto result = session.getResult();
    const auto take = session.getTake();
    if (result == nullptr || take == nullptr)
        return;

    // the stutter, then the recording from the start of the syllable on
    const int resultLength = result->audio.getNumSamples();
    int wordStart = 0, wordLength = 0;

    if (juce::approximatelyEqual (take->sampleRate, result->sampleRate))
    {
        wordStart = Renderer::syllableRange (*take, session.getSelection()).getStart();
        wordLength = take->getNumSamples() - wordStart;
    }

    auto buffer = std::make_unique<juce::AudioBuffer<float>> (2, resultLength + wordLength);
    buffer->clear();

    for (int ch = 0; ch < 2; ++ch)
    {
        buffer->copyFrom (ch, 0, result->audio, juce::jmin (ch, result->audio.getNumChannels() - 1), 0, resultLength);

        if (wordLength > 0)
            buffer->copyFrom (ch, resultLength, take->audio, juce::jmin (ch, take->audio.getNumChannels() - 1), wordStart, wordLength);
    }

    contextResultFraction = (double) resultLength / (double) buffer->getNumSamples();
    playCustom (std::move (buffer), result->sampleRate, CustomPlay::context);
}

void ChoppaEditor::playRaw()
{
    auto& preview = session.getPreview();

    if (customPlay == CustomPlay::raw)
    {
        preview.stop();
        customPlay = CustomPlay::none;
        return;
    }

    const auto take = session.getTake();
    if (take == nullptr || take->isEmpty())
        return;

    auto buffer = std::make_unique<juce::AudioBuffer<float>> (2, take->getNumSamples());
    for (int ch = 0; ch < 2; ++ch)
        buffer->copyFrom (ch, 0, take->audio, juce::jmin (ch, take->audio.getNumChannels() - 1), 0, take->getNumSamples());

    playCustom (std::move (buffer), take->sampleRate, CustomPlay::raw);
}

void ChoppaEditor::audition (int repeat)
{
    const auto result = session.getResult();
    if (result == nullptr || ! hasLayout || result->sampleRate <= 0.0)
        return;

    // from the first hit of this repeat to the next repeat (or to the word)
    double start = -1.0, end = layout.total;

    for (const auto& hit : layout.hits)
    {
        const double t = layout.firstHitTime() + hit.time;

        if (hit.index == repeat && start < 0.0)
            start = t;
        else if (start >= 0.0 && hit.index != repeat)
        {
            end = t;
            break;
        }
    }

    if (start < 0.0)
        return;

    const int total = result->audio.getNumSamples();
    const int s0 = juce::jlimit (0, total, (int) std::round (start * result->sampleRate));
    const int s1 = juce::jlimit (s0, total, (int) std::round (end * result->sampleRate));
    const int length = s1 - s0;
    if (length < 16)
        return;

    auto buffer = std::make_unique<juce::AudioBuffer<float>> (2, length);
    for (int ch = 0; ch < 2; ++ch)
        buffer->copyFrom (ch, 0, result->audio, juce::jmin (ch, result->audio.getNumChannels() - 1), s0, length);

    const int fade = juce::jmin (length / 4, (int) (0.005 * result->sampleRate));
    if (fade > 1)
        buffer->applyGainRamp (length - fade, fade, 1.0f, 0.0f);

    auditionRepeat = repeat;
    playCustom (std::move (buffer), result->sampleRate, CustomPlay::audition);
    statusBar.flashMessage ("Repeat " + juce::String (repeat + 1) + " on its own.");
}

void ChoppaEditor::selectSyllableAt (double position)
{
    std::vector<double> starts, ends;
    session.getSnapPoints (starts, ends);
    const size_t n = juce::jmin (starts.size(), ends.size());

    if (n == 0)
        return;

    size_t best = 0;
    double bestDistance = 1.0e9;

    for (size_t i = 0; i < n; ++i)
    {
        const double d = position < starts[i] ? starts[i] - position : position > ends[i] ? position - ends[i] : 0.0;
        if (d < bestDistance)
        {
            bestDistance = d;
            best = i;
        }
    }

    // only when the click is on (or close to) a syllable
    if (bestDistance > 0.03)
        return;

    session.setSelection ({ starts[best], ends[best] });
    statusBar.flashMessage ("Syllable " + juce::String ((int) best + 1) + " of " + juce::String ((int) n) + " picked.");
}

void ChoppaEditor::startClipDrag()
{
    if (session.getResult() == nullptr)
        return;

    const auto file = session.exportResult();

    if (! file.existsAsFile())
    {
        statusBar.flashMessage ("Could not write the WAV file to " + session.getRendersFolder().getFullPathName());
        return;
    }

    statusBar.flashMessage ("Put the *end* of the clip on the *start* of the word.", 6000);
    vibe::performClipDrag (file, this);
}

bool ChoppaEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    const auto folder = session.getRendersFolder();

    for (const auto& path : files)
    {
        const juce::File f (path);
        if (f.isAChildOf (folder))
            return false;   // our own clip dragged back onto the plugin

        if (f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg"))
            return true;
    }

    return false;
}

void ChoppaEditor::filesDropped (const juce::StringArray& files, int, int)
{
    juce::String message;

    if (session.loadAudioFile (juce::File (files[0]), message))
        statusBar.flashMessage ("Loaded *" + juce::File (files[0]).getFileName() + "*. " + message, 5000);
    else
        statusBar.flashMessage (message, 5000);
}

//==============================================================================
void ChoppaEditor::timerCallback()
{
    // the recording
    if (session.getTakeRevision() != lastTakeRevision)
    {
        lastTakeRevision = session.getTakeRevision();
        wave.setTake (session.getTake());

        std::vector<double> starts, ends;
        session.getSnapPoints (starts, ends);
        wave.setSnapPoints (std::move (starts), std::move (ends));
    }

    if (session.getSelectionRevision() != lastSelectionRevision)
    {
        lastSelectionRevision = session.getSelectionRevision();
        wave.setSelection (session.getSelection());
    }

    if (session.getResultRevision() != lastResultRevision)
    {
        lastResultRevision = session.getResultRevision();
        stutter.setClip (session.getResult());
    }

    // the settings
    const auto settings = audioProcessor.getSettings();
    shown = settings;
    const int count = repeatCount (settings);
    const double bpm = session.getBpm();
    const double syllable = syllableSeconds();
    const bool hasTake = session.getTake() != nullptr;

    auto newLayout = makeLayout (settings, bpm, syllable);
    if (! sameLayout (newLayout, layout) || hasTake != hasLayout)
    {
        layout = std::move (newLayout);
        hasLayout = hasTake;
        stutter.setLayout (layout, hasLayout);
    }

    bars.setState (count, settings.volume, settings.mute);
    matrix.setValues (settings, count);

    for (auto* card : cards)
        card->refresh (settings);

    const int maxCount = maxRepeatsFor (settings);
    if (! juce::approximatelyEqual (repeatsKnob.getMaximum(), (double) maxCount))
        repeatsKnob.setRange (1.0, (double) maxCount, 1.0);
    if (! repeatsDragging && ! juce::approximatelyEqual (repeatsKnob.getValue(), (double) juce::jmin (settings.repeats, maxCount)))
        repeatsKnob.setValue (settings.repeats, juce::dontSendNotification);
    repeatsKnob.setAlpha (settings.full ? 0.55f : 1.0f);

    dotButton.setToggleState (settings.timing == Timing::dotted, juce::dontSendNotification);
    tripButton.setToggleState (settings.timing == Timing::triplet, juce::dontSendNotification);
    toneKnob.setAlpha (settings.on[arp] ? 0.4f : 1.0f);
    gridButtons->setAlpha (settings.full ? 0.55f : 1.0f);

    // texts painted by the window: repaint only when they change
    const auto key = juce::String (layout.total, 3) + clipLengthLabel (layout) + (hasTake ? "t" : "-")
                   + toneLabel (settings) + buildLabel (settings.build) + lengthLabel (settings, bpm, syllable)
                   + juce::String (settings.tone) + juce::String (settings.build) + juce::String (settings.length)
                   + (settings.on[arp] ? "a" : "") + juce::String (bpm) + (session.hasHostTempo() ? "h" : "")
                   + juce::String (syllable, 3) + (settings.full ? "f" : "") + juce::String (settings.grid)
                   + juce::String ((int) settings.timing);
    if (key != infoKey)
    {
        infoKey = key;
        content.repaint (16, 50, 968, 36);
        content.repaint (16, 380, 316, 328);
        content.repaint (780, 754, 204, 22);
        repeatsKnob.repaint();
    }

    // undo + presets
    auto& history = audioProcessor.getUndoHistory();
    history.track (settings, juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown());
    undoButton.setEnabled (history.canUndo (settings));
    redoButton.setEnabled (history.canRedo (settings));

    const auto presetName = audioProcessor.getPresetDisplayName();
    if (presetButton.getButtonText() != presetName)
        presetButton.setButtonText (presetName);

    // playback
    auto& preview = session.getPreview();
    const auto playing = preview.getPlayingSource();

    // CONTEXT / RAW / single repeats: playing until the custom buffer has started and finished
    if (playing == Source::custom)
        customStartTicks = 0;
    else if (customStartTicks > 0)
        --customStartTicks;
    else
        customPlay = CustomPlay::none;

    double stutterHead = -1.0, waveHead = -1.0;

    if (playing == Source::fx)
        stutterHead = preview.getPosition();
    else if (customPlay == CustomPlay::context && contextResultFraction > 0.0)
    {
        const double pos = preview.getPosition();
        if (pos < contextResultFraction)
            stutterHead = pos / contextResultFraction;
    }
    else if (customPlay == CustomPlay::raw)
    {
        const auto sel = session.getSelection();
        if (sel.end > sel.start)
            waveHead = (preview.getPosition() - sel.start) / (sel.end - sel.start);
    }

    stutter.setPlayhead (stutterHead);
    wave.setPlayhead (waveHead);

    const int active = customPlay == CustomPlay::audition ? auditionRepeat : -1;
    stutter.setActiveRepeat (active);
    bars.setActiveRepeat (active);
    matrix.setActiveRepeat (active);

    auto setPlayButton = [] (juce::TextButton& b, bool isPlaying, const char* label)
    {
        b.setButtonText (isPlaying ? "STOP" : label);
        b.setToggleState (isPlaying, juce::dontSendNotification);
    };

    const bool hasResult = session.getResult() != nullptr;
    setPlayButton (listenButton, playing == Source::fx, "LISTEN");
    setPlayButton (contextButton, customPlay == CustomPlay::context, "CONTEXT");
    setPlayButton (rawButton, customPlay == CustomPlay::raw, "RAW");
    listenButton.setEnabled (hasResult);
    contextButton.setEnabled (hasResult);
    rawButton.setEnabled (hasTake);
    resetBarsButton.setEnabled (hasTake);

    // input + recording
    const bool open = session.getCapture().isInputOpen();
    inputButton.setButtonText (open ? "INPUT OPEN" : "INPUT CLOSED");
    inputButton.setToggleState (open, juce::dontSendNotification);

    const bool wasRecording = recording;
    recording = session.getCapture().isRecording();
    recordingSeconds = session.getCapture().getRecordingSeconds();
    if (recording || wasRecording)
        content.repaint (584, 56, 400, 26);

    wave.setBusy (false);
    stutter.setBusy (session.isRendering() && hasTake);
    dragStrip.setReady (hasResult, hasResult ? "DRAG RESULT" : "NO RESULT YET");

    const auto empty = open ? juce::String ("Play the word on this track: choppa is listening (INPUT OPEN).\nOr drop an audio file here.")
                            : juce::String ("INPUT is closed. Open it and play the word,\nor drop an audio file here.");
    wave.setEmptyText (empty);
    stutter.setEmptyText (hasTake ? juce::String ("Rendering ...") : juce::String ("The stutter appears here."));

    updateStatus();
}

void ChoppaEditor::updateStatus()
{
    auto& capture = session.getCapture();
    const auto take = session.getTake();
    juce::String text;

    if (capture.isRecording())
        text = "*REC* recording ... " + juce::String (capture.getRecordingSeconds(), 1) + " s";
    else if (take == nullptr)
        text = capture.isInputOpen() ? "Waiting for audio: play the word on this track. *INPUT* is open."
                                     : "*INPUT CLOSED*: open it and play the word, or drop an audio file here.";
    else if (session.isRendering())
        text = "Rendering ...";
    else
    {
        text = "Ready: *drag into your DAW*  |  " + compactNumber (take->sampleRate / 1000.0) + " kHz  |  "
             + juce::String (repeatCount (shown)) + (repeatCount (shown) == 1 ? " repeat" : " repeats");

        if (auto r = session.getResult())
            text += "  |  clip " + juce::String (r->audio.getNumSamples() / r->sampleRate, 2) + " s";
    }

    statusBar.setStateText (text);
}

} // namespace choppa
