#pragma once

#include <vibe_ui/vibe_ui.h>
#include "PluginProcessor.h"
#include "ChoppaComponents.h"

namespace choppa
{

/** The window of RISER - choppa. Everything is laid out on a fixed 1000 x 780 canvas
    that is scaled as a whole when the window is resized. */
class ChoppaEditor : public juce::AudioProcessorEditor,
                     public juce::FileDragAndDropTarget,
                     private juce::Timer
{
public:
    explicit ChoppaEditor (ChoppaProcessor&);
    ~ChoppaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    static constexpr int designWidth = 1000, designHeight = 780;

private:
    class Content : public juce::Component
    {
    public:
        explicit Content (ChoppaEditor& owner) : editor (owner) {}
        void paint (juce::Graphics& g) override  { editor.paintContent (g); }
        void resized() override                  { editor.layoutContent(); }
    private:
        ChoppaEditor& editor;
    };

    enum class CustomPlay { none, context, raw, audition };

    void timerCallback() override;
    void paintContent (juce::Graphics&);
    void layoutContent();
    void updateStatus();

    void showSoundTab (bool sound);
    void showPresetMenu();
    void stepPreset (int delta);
    void loadPresetAt (int listIndex);   ///< factory presets first, then the user's
    void undo();
    void redo();

    void playContext();
    void playRaw();
    void audition (int repeat);
    void playCustom (std::unique_ptr<juce::AudioBuffer<float>> buffer, double sampleRate, CustomPlay kind);
    void selectSyllableAt (double position01);
    void startClipDrag();

    void setParameter (const char* id, float value);   ///< one complete gesture, in parameter units
    double syllableSeconds() const;

    ChoppaProcessor& audioProcessor;
    vibe::ClipSession& session;
    vibe::Theme theme = choppaTheme();
    ChoppaLook lookAndFeel { theme };

    Content content { *this };

    // header
    juce::TextButton inputButton, helpButton { "?" };
    IconButton undoButton { IconButton::Icon::undo, theme }, redoButton { IconButton::Icon::redo, theme };
    IconButton previousButton { IconButton::Icon::previous, theme }, nextButton { IconButton::Icon::next, theme };
    IconButton diceButton { IconButton::Icon::dice, theme }, saveButton { IconButton::Icon::save, theme };
    juce::TextButton presetButton;

    // listen + displays
    juce::TextButton listenButton { "LISTEN" }, contextButton { "CONTEXT" }, rawButton { "RAW" };
    vibe::WaveformView wave { theme };
    StutterView stutter { theme };
    RepeatBars bars { theme };
    juce::TextButton resetBarsButton { "RESET" };

    // left panel
    vibe::BigKnob repeatsKnob;
    std::unique_ptr<juce::ParameterAttachment> repeatsAttachment;
    bool repeatsDragging = false;
    juce::TextButton fitBeatButton { "FIT BEAT" }, fullButton { "FULL" }, dotButton { "DOT" }, tripButton { "TRIP" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fitBeatAttachment, fullAttachment;
    std::unique_ptr<Segmented> gridButtons;
    SmallKnob toneKnob { juce::Colour (0xffb38bff), true };
    SmallKnob buildKnob { juce::Colour (0xffff4f9a), true };
    SmallKnob lengthKnob { juce::Colour (0xff6f8bff), false };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> toneAttachment, buildAttachment, lengthAttachment;

    // right panel
    juce::TextButton soundTab { "SOUND" }, patternTab { "PATTERN" };
    juce::OwnedArray<ModuleCard> cards;
    std::unique_ptr<Segmented> toneModeButtons;
    PatternMatrix matrix { theme };

    // bottom
    vibe::DragOutStrip dragStrip { theme };
    vibe::FolderButton folderButton { theme };
    vibe::StatusBar statusBar { theme };
    vibe::HoverHelp hoverHelp { statusBar };
    std::unique_ptr<vibe::HelpOverlay> helpOverlay;
    SaveOverlay saveOverlay { theme };
    juce::TooltipWindow tooltipWindow { this, 700 };

    // what is shown
    Settings shown;
    Layout layout;
    bool hasLayout = false, soundTabShown = true;
    int lastTakeRevision = -1, lastSelectionRevision = -1, lastResultRevision = -1;
    bool recording = false;
    double recordingSeconds = 0.0;
    juce::String infoKey;

    CustomPlay customPlay = CustomPlay::none;
    int customStartTicks = 0;   ///< timer ticks to wait for the audio thread to start a custom buffer
    double contextResultFraction = 1.0;
    int auditionRepeat = -1;

    juce::Random random;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoppaEditor)
};

} // namespace choppa
