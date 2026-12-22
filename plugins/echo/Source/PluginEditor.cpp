#include "PluginEditor.h"

namespace echo
{

using Mode = vibe::WaveformView::Mode;
using Source = vibe::PreviewPlayer::Source;

vibe::Theme makeEchoTheme()
{
    vibe::Theme t;
    t.accent      = juce::Colour (0xff36c8ff);   // cyan
    t.accentLight = juce::Colour (0xffb4f2ff);   // ice
    t.cool        = juce::Colour (0xff9b6bff);   // violet, far end of the clip
    return t;
}

namespace Tips
{
    static const char* knob =
        "REPEATS: how many echoes lead into the word\n"
        "From 2 to 14. More repeats = a longer run-up. The length follows the grid and your DAW tempo.\n"
        "Drag up/down, scroll or use the arrow keys. Double-click goes back to 8.";
    static const char* grids[] = {
        "1/2: half notes\nThe widest spacing, for slow, sweeping run-ups.",
        "1/4: quarter notes\nRoomy, every echo is easy to hear on its own.",
        "1/8: eighth notes\nThe default and the safest starting point.",
        "1/16: sixteenth notes\nTight and driving.",
        "1/32: thirty-second notes\nAlmost a stutter, very dense.",
        "1/64: sixty-fourth notes\nFor half-time beats (e.g. 70 BPM): gives you the fast echoes that 1/32 gives at full tempo."
    };
    static const char* dot =
        "DOT: dotted notes\n"
        "One and a half times the note value. The echoes limp against the beat. Click again for straight notes.";
    static const char* trip =
        "TRIP: triplets\n"
        "Two thirds of the note value: three echoes in the space of two. Click again for straight notes.";
    static const char* classic =
        "CLASSIC: the core sound\n"
        "Clean echoes with slightly softened highs. Fits almost every voice.";
    static const char* phone =
        "PHONE: telephone band\n"
        "Lows and highs are cut and the band opens up towards the word. The echoes step further back.";
    static const char* chorus =
        "CHORUS: wide and floating\n"
        "Slightly detuned copies make the echoes wider and softer.";
    static const char* pingPong =
        "PING-PONG: left, right, left ... on top of any character\n"
        "The echoes alternate sides. The further away, the wider; towards the word they close in on the middle.\n"
        "Click to switch it on or off.";
    static const char* input =
        "INPUT: recording on or off\n"
        "OPEN: the next thing that plays on this track is recorded (up to 10 s).\n"
        "CLOSED: the current recording is kept. Close it once the run-up sits on the same track.";
    static const char* fx =
        "FX: the finished run-up\n"
        "Drag the dot on the line to make the echoes swell earlier or later. Drag the waveform into your DAW.";
    static const char* raw =
        "RAW: your recording\n"
        "Move the two handles around the syllable that gets repeated. They snap to syllables, hold Alt to place them freely.";
    static const char* listen =
        "LISTEN: play / stop\n"
        "Plays the run-up (FX) or the chosen part of the recording (RAW).";
    static const char* drag =
        "Drag the run-up into your DAW\n"
        "Put the END of the clip exactly on the START of the word.";
    static const char* folder =
        "Open folder\n"
        "All exported run-ups are kept in Documents/RISER/echo.";
    static const char* help = "Quick guide\nHow echo works, step by step.";
}

/** 48.0 -> "48", 44.1 -> "44.1" */
static juce::String compactNumber (double value)
{
    auto s = juce::String (value, 1);
    return s.endsWith (".0") ? s.dropLastCharacters (2) : s;
}

static const char* characterMessage (int index)
{
    switch (index)
    {
        case 1:  return "*PHONE*: narrow telephone band that opens up towards the word.";
        case 2:  return "*CHORUS*: detuned copies, wider and softer.";
        default: return "*CLASSIC*: the core sound, clean echoes.";
    }
}

//==============================================================================
EchoEditor::EchoEditor (EchoProcessor& p)
    : AudioProcessorEditor (p), audioProcessor (p), session (p.getSession())
{
    setLookAndFeel (&lookAndFeel);
    auto& params = audioProcessor.getParameters();

    addAndMakeVisible (content);

    // header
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
        helpOverlay->grabKeyboardFocus();
    };

    // view + listen
    fxButton.setTooltip (Tips::fx);
    rawButton.setTooltip (Tips::raw);
    listenButton.setTooltip (Tips::listen);
    fxButton.onClick  = [this] { setViewMode (Mode::fx, true); };
    rawButton.onClick = [this] { setViewMode (Mode::raw, true); };
    listenButton.onClick = [this]
    {
        session.listen (viewMode == Mode::fx ? Source::fx : Source::raw);
    };

    // waveform
    wave.setCurveEnabled (true);
    wave.onCurveGestureStart = [this]
    {
        if (auto* param = audioProcessor.getParameters().getParameter (ParamIDs::curve.getParamID()))
            param->beginChangeGesture();
        curveGestureActive = true;
    };
    wave.onCurveChange = [this] (double c) { setCurveFromUi (c); };
    wave.onCurveGestureEnd = [this]
    {
        if (auto* param = audioProcessor.getParameters().getParameter (ParamIDs::curve.getParamID()))
            param->endChangeGesture();
        curveGestureActive = false;
    };
    wave.onSelectionChange = [this] (vibe::Selection s) { session.setSelection (s); };
    wave.onSelectionReset = [this]
    {
        session.resetSelection();
        statusBar.flashMessage ("Selection reset to the first syllable.");
    };
    wave.onDragOut = [this] { startClipDrag(); };

    // knob
    repeatsKnob.setTooltip (Tips::knob);
    repeatsAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        params, ParamIDs::repeats.getParamID(), repeatsKnob);
    repeatsKnob.keyboardStep = 1.0;
    repeatsKnob.setMouseDragSensitivity (160);
    repeatsKnob.setDoubleClickReturnValue (true, (double) defaultRepeats);
    repeatsKnob.getCentreText = [this] (double v) -> std::pair<juce::String, juce::String>
    {
        Params q = audioProcessor.getParamsSnapshot();
        q.repeats = juce::roundToInt (v);
        return { juce::String (q.repeats), juce::String (clipSeconds (q, session.getBpm()), 1) + " s" };
    };

    // grid
    gridButtons = std::make_unique<vibe::ChoiceButtons> (
        *params.getParameter (ParamIDs::grid.getParamID()), gridChoices,
        juce::StringArray (Tips::grids, 6));
    gridButtons->onUserClick = [this] (int i)
    {
        statusBar.flashMessage ("*GRID* " + gridChoices[i] + ": the echoes follow your DAW tempo.");
        setViewMode (Mode::fx, false);
    };

    dotButton.setTooltip (Tips::dot);
    tripButton.setTooltip (Tips::trip);
    dotButton.onClick  = [this] { toggleFeel (Feel::dotted); };
    tripButton.onClick = [this] { toggleFeel (Feel::triplet); };
    feelAttachment = std::make_unique<juce::ParameterAttachment> (
        *params.getParameter (ParamIDs::feel.getParamID()),
        [this] (float v) { showFeel (juce::roundToInt (v)); }, nullptr);
    feelAttachment->sendInitialUpdate();

    // character
    characterButtons = std::make_unique<vibe::ChoiceButtons> (
        *params.getParameter (ParamIDs::character.getParamID()),
        juce::StringArray { "CLASSIC", "PHONE", "CHORUS" },
        juce::StringArray { Tips::classic, Tips::phone, Tips::chorus });
    characterButtons->onUserClick = [this] (int i)
    {
        statusBar.flashMessage (characterMessage (i));
        setViewMode (Mode::fx, false);
    };

    // ping-pong
    pingPongButton.setTooltip (Tips::pingPong);
    pingPongButton.setClickingTogglesState (true);
    pingPongAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        params, ParamIDs::pingPong.getParamID(), pingPongButton);
    pingPongButton.onClick = [this]
    {
        statusBar.flashMessage (pingPongButton.getToggleState()
            ? "*PING-PONG* on: the echoes alternate left and right and close in on the word."
            : "*PING-PONG* off.");
        setViewMode (Mode::fx, false);
    };

    // drag + folder
    dragStrip.setTooltip (Tips::drag);
    dragStrip.onStartDrag = [this] { startClipDrag(); };
    folderButton.setTooltip (Tips::folder);
    folderButton.onClick = [this] { session.getRendersFolder().startAsProcess(); };

    // ids make the buttons findable for the screenshot tool (tools/ui_snapshot)
    fxButton.setComponentID ("fx");
    rawButton.setComponentID ("raw");
    helpButton.setComponentID ("help");

    for (auto* c : std::initializer_list<juce::Component*> {
             &inputButton, &helpButton, &fxButton, &rawButton, &listenButton, &wave, &repeatsKnob,
             gridButtons.get(), &dotButton, &tripButton, characterButtons.get(), &pingPongButton,
             &dragStrip, &folderButton, &statusBar })
        content.addAndMakeVisible (c);

    helpOverlay = std::make_unique<vibe::HelpOverlay> (
        theme, "RISER - echo  |  quick guide",
        juce::StringArray {
            "Put echo on the vocal track as an effect. INPUT must say OPEN.",
            "Play the word in your DAW. echo records it (up to 10 s) and builds the run-up right away. "
            "You can also drop an audio file onto the plugin.",
            "RAW: move the two handles around the syllable that gets repeated "
            "(they snap to syllables, hold Alt to place them freely). Double-click resets.",
            "FX: the big knob sets how many REPEATS, GRID (DOT / TRIP) their spacing. Pick a character, "
            "add PING-PONG if you like. Drag the dot on the line: up = earlier swell, down = later swell.",
            "Drag the run-up into your DAW (cyan bar or the waveform). Put the END of the clip on the START of the word. "
            "The echoes then sit on your DAW grid.",
            "Set INPUT to CLOSED, so the run-up on the same track is not recorded again."
        },
        "Exported run-ups are kept in Documents/RISER/echo.   Click anywhere to close.");
    content.addChildComponent (*helpOverlay);

    content.addMouseListener (&hoverHelp, true);

    setViewMode (Mode::fx, false);

    setResizable (true, true);
    setResizeLimits (designWidth * 3 / 4, designHeight * 3 / 4, designWidth * 2, designHeight * 2);
    if (auto* sizeLimits = getConstrainer())
        sizeLimits->setFixedAspectRatio ((double) designWidth / designHeight);
    setSize (designWidth, designHeight);

    timerCallback();
    startTimerHz (30);
}

EchoEditor::~EchoEditor()
{
    stopTimer();
    content.removeMouseListener (&hoverHelp);
    setLookAndFeel (nullptr);
}

//==============================================================================
void EchoEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme.background);
}

void EchoEditor::resized()
{
    const float scale = (float) getWidth() / (float) designWidth;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, designWidth, designHeight);
}

void EchoEditor::layoutContent()
{
    inputButton.setBounds (604, 12, 140, 30);
    helpButton.setBounds (564, 12, 30, 30);

    fxButton.setBounds (16, 56, 64, 26);
    rawButton.setBounds (86, 56, 64, 26);
    listenButton.setBounds (636, 56, 108, 26);

    wave.setBounds (16, 88, 728, 204);

    repeatsKnob.setBounds (22, 300, 152, 152);

    gridButtons->setBounds (200, 322, 372, 36);
    dotButton.setBounds (586, 322, 76, 36);
    tripButton.setBounds (668, 322, 76, 36);

    characterButtons->setBounds (200, 398, 372, 36);
    pingPongButton.setBounds (586, 398, 158, 36);

    dragStrip.setBounds (16, 476, 672, 38);
    folderButton.setBounds (696, 476, 48, 38);
    statusBar.setBounds (16, 516, 728, 22);

    helpOverlay->setBounds (content.getLocalBounds());
}

void EchoEditor::paintContent (juce::Graphics& g)
{
    g.fillAll (theme.background);

    // header
    g.setColour (theme.textDim);
    g.setFont (vibe::Theme::font (12.0f, true));
    g.drawText ("R I S E R", 20, 10, 200, 14, juce::Justification::centredLeft);

    juce::ColourGradient titleGrad (theme.accent, 20.0f, 0.0f, theme.accentLight, 120.0f, 0.0f, false);
    g.setGradientFill (titleGrad);
    g.setFont (vibe::Theme::font (26.0f, true));
    g.drawText ("echo", 18, 22, 300, 28, juce::Justification::centredLeft);

    g.setColour (theme.textDim);
    g.setFont (vibe::Theme::font (12.0f));
    g.drawText ("reverse delay riser", 84, 30, 200, 18, juce::Justification::centredLeft);

    // recording indicator
    if (recording)
    {
        g.setColour (juce::Colour (0xffff4d5e));
        g.fillEllipse (424.0f, 21.0f, 10.0f, 10.0f);
        g.setFont (vibe::Theme::font (13.0f, true));
        g.drawText ("REC " + juce::String (recordingSeconds, 1) + " s", 440, 16, 110, 20, juce::Justification::centredLeft);
    }

    // captions
    g.setColour (theme.textDim);
    g.setFont (vibe::Theme::font (11.5f, true));
    g.drawText ("REPEATS", 22, 452, 152, 16, juce::Justification::centred);
    g.drawText ("GRID", 202, 302, 200, 16, juce::Justification::centredLeft);
    g.drawText ("CHARACTER", 202, 378, 200, 16, juce::Justification::centredLeft);
    g.drawText ("STEREO", 588, 378, 156, 16, juce::Justification::centredLeft);

    g.setFont (vibe::Theme::font (11.5f));
    g.drawText ("synced to " + compactNumber (session.getBpm()) + " BPM"
                    + (session.hasHostTempo() ? "" : " (no DAW tempo yet)"),
                420, 302, 324, 16, juce::Justification::centredRight);

    // divider
    g.setColour (theme.outline);
    g.drawHorizontalLine (468, 16.0f, 744.0f);
}

//==============================================================================
void EchoEditor::showFeel (int feelIndex)
{
    dotButton.setToggleState (feelIndex == (int) Feel::dotted, juce::dontSendNotification);
    tripButton.setToggleState (feelIndex == (int) Feel::triplet, juce::dontSendNotification);
}

void EchoEditor::toggleFeel (Feel feel)
{
    // DOT and TRIP exclude each other; clicking the active one goes back to straight notes
    const bool wasOn = audioProcessor.getParamsSnapshot().feel == feel;
    const int next = wasOn ? (int) Feel::straight : (int) feel;

    feelAttachment->setValueAsCompleteGesture ((float) next);
    showFeel (next);

    if (next == (int) Feel::dotted)
        statusBar.flashMessage ("*DOT*: dotted notes, the echoes limp against the beat.");
    else if (next == (int) Feel::triplet)
        statusBar.flashMessage ("*TRIP*: triplets, three echoes in the space of two.");
    else
        statusBar.flashMessage ("Straight notes.");

    setViewMode (Mode::fx, false);
}

juce::String EchoEditor::gridLabel() const
{
    const auto p = audioProcessor.getParamsSnapshot();
    auto s = "1/" + juce::String (p.gridDenominator);
    if (p.feel == Feel::dotted)  s << " dotted";
    if (p.feel == Feel::triplet) s << " triplets";
    return s;
}

void EchoEditor::setViewMode (Mode mode, bool announce)
{
    viewMode = mode;
    wave.setMode (mode);
    fxButton.setToggleState (mode == Mode::fx, juce::dontSendNotification);
    rawButton.setToggleState (mode == Mode::raw, juce::dontSendNotification);

    if (mode == Mode::fx)
    {
        wave.setTagText ("FX  |  drag into your DAW");
        wave.setTooltip (Tips::fx);
    }
    else
    {
        wave.setTagText ("RAW  |  drag the handles to choose the syllable");
        wave.setTooltip (Tips::raw);
    }

    if (announce)
        statusBar.flashMessage (mode == Mode::fx
            ? "*FX*: the finished run-up. Drag the dot to shape the swell."
            : "*RAW*: your recording. Move the handles around the syllable.");
}

void EchoEditor::setCurveFromUi (double c)
{
    if (auto* param = audioProcessor.getParameters().getParameter (ParamIDs::curve.getParamID()))
    {
        const bool needsGesture = ! curveGestureActive;
        if (needsGesture) param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 ((float) c));
        if (needsGesture) param->endChangeGesture();
    }
}

void EchoEditor::startClipDrag()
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

bool EchoEditor::isInterestedInFileDrag (const juce::StringArray& files)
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

void EchoEditor::filesDropped (const juce::StringArray& files, int, int)
{
    juce::String message;

    if (session.loadAudioFile (juce::File (files[0]), message))
    {
        statusBar.flashMessage ("Loaded *" + juce::File (files[0]).getFileName() + "*. " + message, 5000);
        setViewMode (Mode::fx, false);
    }
    else
    {
        statusBar.flashMessage (message, 5000);
    }
}

//==============================================================================
void EchoEditor::timerCallback()
{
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
        wave.setClip (session.getResult());
    }

    const auto params = audioProcessor.getParamsSnapshot();
    wave.setCurve (params.curve);
    wave.setBusy (session.isRendering());
    wave.setInfoText (viewMode == Mode::fx ? juce::String (params.repeats) + " repeats  |  " + gridLabel() : juce::String());

    // the knob shows the length in seconds, which also depends on grid and tempo
    if (! juce::exactlyEqual (session.getBpm(), lastBpm) || session.hasHostTempo() != lastHostTempo)
    {
        lastBpm = session.getBpm();
        lastHostTempo = session.hasHostTempo();
        content.repaint (400, 300, 344, 20);
    }

    const double seconds = clipSeconds (params, session.getBpm());
    if (! juce::exactlyEqual (seconds, lastClipSeconds))
    {
        lastClipSeconds = seconds;
        repeatsKnob.repaint();
    }

    auto& preview = session.getPreview();
    const auto playing = preview.getPlayingSource();
    const bool playingThisView = (playing == Source::fx && viewMode == Mode::fx)
                              || (playing == Source::raw && viewMode == Mode::raw);
    wave.setPlayhead (playingThisView ? preview.getPosition() : -1.0);
    listenButton.setButtonText (playing != Source::none ? "STOP" : "LISTEN");
    listenButton.setToggleState (playing != Source::none, juce::dontSendNotification);

    const bool open = session.getCapture().isInputOpen();
    inputButton.setButtonText (open ? "INPUT OPEN" : "INPUT CLOSED");
    inputButton.setToggleState (open, juce::dontSendNotification);

    const bool wasRecording = recording;
    recording = session.getCapture().isRecording();
    recordingSeconds = session.getCapture().getRecordingSeconds();
    if (recording || wasRecording)
        content.repaint (400, 10, 160, 32);

    const bool hasResult = session.getResult() != nullptr;
    dragStrip.setReady (hasResult, hasResult ? "DRAG INTO DAW" : "NO RUN-UP YET");

    wave.setEmptyText (open ? "Play the word on this track: echo is listening (INPUT OPEN).\nOr drop an audio file here."
                            : "INPUT is closed. Open it and play the word,\nor drop an audio file here.");

    updateStatus();
}

void EchoEditor::updateStatus()
{
    auto& capture = session.getCapture();
    const auto take = session.getTake();
    juce::String text;

    if (capture.isRecording())
    {
        text = "*REC* recording ... " + juce::String (capture.getRecordingSeconds(), 1) + " s";
    }
    else if (take == nullptr)
    {
        text = capture.isInputOpen() ? "Waiting for audio: play the word on this track. *INPUT* is open."
                                     : "*INPUT CLOSED*: open it and play the word, or drop an audio file here.";
    }
    else if (session.isRendering())
    {
        text = "Rendering ...";
    }
    else
    {
        text = "Ready: *drag into your DAW*  |  " + compactNumber (take->sampleRate / 1000.0) + " kHz  |  "
             + compactNumber (session.getBpm()) + " BPM" + (session.hasHostTempo() ? "" : " (no DAW tempo yet)");

        if (auto r = session.getResult())
            text += "  |  clip " + juce::String (r->audio.getNumSamples() / r->sampleRate, 2) + " s";
    }

    statusBar.setStateText (text);
}

} // namespace echo
