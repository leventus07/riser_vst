#pragma once

#include <vibe_ui/vibe_ui.h>
#include "PluginProcessor.h"

namespace preverse
{

/** The window of RISER - preVerse. Everything is laid out on a fixed 760 x 540 canvas
    that is scaled as a whole when the window is resized. */
class PreVerseEditor : public juce::AudioProcessorEditor,
                       public juce::FileDragAndDropTarget,
                       private juce::Timer
{
public:
    explicit PreVerseEditor (PreVerseProcessor&);
    ~PreVerseEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    static constexpr int designWidth = 760, designHeight = 540;

private:
    class Content : public juce::Component
    {
    public:
        explicit Content (PreVerseEditor& owner) : editor (owner) {}
        void paint (juce::Graphics& g) override  { editor.paintContent (g); }
        void resized() override                  { editor.layoutContent(); }
    private:
        PreVerseEditor& editor;
    };

    void timerCallback() override;
    void paintContent (juce::Graphics&);
    void layoutContent();
    void setViewMode (vibe::WaveformView::Mode mode, bool announce);
    void startClipDrag();
    void updateStatus();
    void setCurveFromUi (double curve);

    PreVerseProcessor& audioProcessor;
    vibe::ClipSession& session;
    vibe::Theme theme = vibe::Theme::preVerse();
    vibe::VibeLookAndFeel lookAndFeel { theme };

    Content content { *this };

    juce::TextButton inputButton, helpButton { "?" };
    juce::TextButton fxButton { "FX" }, rawButton { "RAW" }, listenButton { "LISTEN" };
    vibe::WaveformView wave { theme };
    vibe::BigKnob lengthKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lengthAttachment;
    std::unique_ptr<vibe::ChoiceButtons> characterButtons, rateButtons;
    juce::TextButton tremoloButton { "TREMOLO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tremoloAttachment;
    vibe::DragOutStrip dragStrip { theme };
    vibe::FolderButton folderButton { theme };
    vibe::StatusBar statusBar { theme };
    vibe::HoverHelp hoverHelp { statusBar };
    std::unique_ptr<vibe::HelpOverlay> helpOverlay;
    juce::TooltipWindow tooltipWindow { this, 700 };

    vibe::WaveformView::Mode viewMode = vibe::WaveformView::Mode::fx;
    int lastTakeRevision = -1, lastSelectionRevision = -1, lastResultRevision = -1;
    bool recording = false;
    double recordingSeconds = 0.0;
    bool curveGestureActive = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PreVerseEditor)
};

} // namespace preverse
