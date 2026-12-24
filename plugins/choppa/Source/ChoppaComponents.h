#pragma once

#include <vibe_ui/vibe_ui.h>
#include "ChoppaSettings.h"
#include "ChoppaParameters.h"

namespace choppa
{

/** RISER - choppa colours: magenta -> violet, plus one colour per module group. */
vibe::Theme choppaTheme();
juce::Colour groupColour (int module);
juce::String groupName (int module);
juce::String moduleName (int module);

//==============================================================================
/** Look: the shared RISER look plus small coloured knobs. */
class ChoppaLook : public vibe::VibeLookAndFeel
{
public:
    explicit ChoppaLook (const vibe::Theme& theme);

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPosProportional,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool shouldDrawButtonAsHighlighted,
                         bool shouldDrawButtonAsDown) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getPopupMenuFont() override;
};

/** The theme of the look and feel a component uses (or the default one). */
vibe::Theme themeOf (const juce::Component&);

//==============================================================================
/** A row of buttons for one choice parameter, in a colour. */
class Segmented : public juce::Component
{
public:
    Segmented (juce::RangedAudioParameter& parameter, const juce::StringArray& labels, juce::Colour colour,
               const juce::StringArray& tooltips = {}, float gap = 3.0f);

    std::function<void (int)> onClick;     ///< after a click changed the value
    std::function<void (int)> onReclick;   ///< the active option was clicked again

    void setOptionEnabled (int index, bool enabled);
    int getIndex() const noexcept          { return current; }
    juce::TextButton& getButton (int i)    { return *buttons[i]; }

    void resized() override;

private:
    void show (int index);

    juce::OwnedArray<juce::TextButton> buttons;
    juce::ParameterAttachment attachment;
    float gap;
    int current = -1;
};

/** One pill that shows the current option of a choice parameter; a click opens a list. */
class Selector : public juce::TextButton
{
public:
    Selector (juce::RangedAudioParameter& parameter, const juce::StringArray& labels, juce::Colour colour);

    std::function<juce::String (int)> labelFor;   ///< optional: dynamic labels
    std::function<void (int)> onChange;
    std::function<void (int)> onReclick;

    void refresh();
    using juce::TextButton::clicked;
    void clicked() override;
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::RangedAudioParameter& parameter;
    juce::StringArray labels;
    juce::Colour colour;
    juce::ParameterAttachment attachment;
    int current = 0;
};

/** Small rotary knob; colour and a value text below it. Bipolar knobs fill from the centre. */
class SmallKnob : public juce::Slider
{
public:
    SmallKnob (juce::Colour colour, bool bipolar = false);

    juce::Colour colour;
    bool bipolar = false;
};

//==============================================================================
/** The low and high cut of PHONE: two dots on a 100 Hz .. 10 kHz band. */
class PhoneBand : public juce::Component,
                  public juce::SettableTooltipClient
{
public:
    PhoneBand (juce::RangedAudioParameter& low, juce::RangedAudioParameter& high, juce::Colour colour);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    static double toX (double hz) noexcept     { return std::log (hz / 100.0) / std::log (100.0); }
    static double toHz (double x) noexcept     { return 100.0 * std::pow (100.0, juce::jlimit (0.0, 1.0, x)); }

    juce::RangedAudioParameter& lowParam;
    juce::RangedAudioParameter& highParam;
    juce::ParameterAttachment lowAttachment, highAttachment;
    juce::Colour colour;
    double low = 450.0, high = 2000.0;
    int dragging = -1;   // 0 = low, 1 = high
};

//==============================================================================
/** One effect module: on/off, its knob and its options. Dims while it is off. */
class ModuleCard : public juce::Component
{
public:
    ModuleCard (juce::AudioProcessorValueTreeState& state, int module, juce::UndoManager* = nullptr);
    ~ModuleCard() override;

    /** Called with a short message for the status line after a click. */
    std::function<void (const juce::String&)> onMessage;
    /** Asks the processor for a new random seed of a module (SCATTER, RANDOM). */
    std::function<void (const char* seedId)> onReseed;

    void refresh (const Settings& settings);   ///< labels that depend on other settings

    void paint (juce::Graphics&) override;
    void resized() override;

    int getModule() const noexcept { return module; }

private:
    juce::RangedAudioParameter& param (const char* id);
    Segmented* addSegmented (const char* id, const juce::StringArray& labels, const juce::StringArray& tips = {});
    Selector* addSelector (const char* id, const juce::StringArray& labels, const juce::String& tip);
    void updateKnobText();
    static void layoutRow (const std::vector<juce::Component*>& row, juce::Rectangle<int> area);
    bool shapeInHeader() const noexcept   { return module == space && riserMode; }

    juce::AudioProcessorValueTreeState& state;
    const int module;
    const juce::Colour colour;

    juce::TextButton onButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAttachment;
    SmallKnob knob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobAttachment;
    juce::String knobCaption, knobValue;

    juce::OwnedArray<Segmented> segments;
    juce::OwnedArray<Selector> selectors;
    std::unique_ptr<PhoneBand> band;
    std::vector<juce::Component*> row1, row2;   // laid out side by side
    std::vector<juce::Component*> riserRow, gateRow;
    Settings current;
    std::vector<double> panPreview;
    bool isOn = false, riserMode = true, firstRefresh = true;
};

//==============================================================================
/** The finished stutter: waveform, where each repeat starts, the riser and fit-beat zones. */
class StutterView : public juce::Component,
                    public juce::SettableTooltipClient
{
public:
    explicit StutterView (const vibe::Theme& theme);

    void setClip (std::shared_ptr<const vibe::RenderOutput> clip);
    void setLayout (const Layout& layout, bool hasLayout);
    void setPlayhead (double position01);   ///< < 0 hides it
    void setEmptyText (const juce::String& text);
    void setBusy (bool busy);
    void setActiveRepeat (int index);

    std::function<void()> onDragOut;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> plotArea() const;

    vibe::Theme theme;
    std::shared_ptr<const vibe::RenderOutput> clip;
    std::vector<float> peaks;
    float maxPeak = 0.0f;
    Layout layout;
    bool hasLayout = false, busy = false, dragStarted = false;
    double playhead = -1.0;
    int activeRepeat = -1;
    juce::String emptyText;
};

/** The bars under the display: volume of every repeat (drag), number = mute (click). */
class RepeatBars : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    explicit RepeatBars (const vibe::Theme& theme);

    void setState (int count, const std::array<float, maxRepeats>& volumes, const std::array<bool, maxRepeats>& mutes);
    void setActiveRepeat (int index);

    std::function<void (int, float)> onVolume;
    std::function<void (int, bool)> onMute;
    std::function<void()> onGestureEnd;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> barArea() const;
    juce::Rectangle<float> numberArea() const;
    int indexAt (float x) const;
    void setFromMouse (juce::Point<float> p);

    vibe::Theme theme;
    int count = 0, activeRepeat = -1;
    std::array<float, maxRepeats> volumes;
    std::array<bool, maxRepeats> mutes {};
    bool draggingBars = false;
    int lastIndex = -1;
    float lastValue = 1.0f;
};

//==============================================================================
/** PATTERN tab: what every module does on each of the first 8 repeats. Click a number to hear it. */
class PatternMatrix : public juce::Component,
                      public juce::SettableTooltipClient
{
public:
    explicit PatternMatrix (const vibe::Theme& theme);

    void setValues (const Settings& settings, int count);
    void setActiveRepeat (int index);

    std::function<void (int)> onAudition;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> cell (int row, int column) const;
    int columnAt (juce::Point<float> p) const;

    vibe::Theme theme;
    std::vector<RepeatValues> values;   // 8 columns
    Settings settings;
    int count = 0, activeRepeat = -1, hoverColumn = -1;
};

//==============================================================================
/** Small square button with a drawn icon. */
class IconButton : public juce::Button
{
public:
    enum class Icon { undo, redo, dice, save, previous, next };

    IconButton (Icon icon, const vibe::Theme& theme);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    Icon icon;
    vibe::Theme theme;
};

/** Text field over the window to name a preset. */
class SaveOverlay : public juce::Component
{
public:
    explicit SaveOverlay (const vibe::Theme& theme);

    std::function<void (const juce::String&)> onSave;
    void open (const juce::String& suggestedName);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void commit();

    vibe::Theme theme;
    juce::TextEditor nameField;
    juce::TextButton saveButton { "SAVE" }, cancelButton { "CANCEL" };
};

} // namespace choppa
