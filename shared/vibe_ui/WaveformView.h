#pragma once

namespace vibe
{

/** The big display of every clip generator.

    FX mode:  the finished clip. A dot on the curve shapes the build-up (optional),
              dragging anywhere else drags the clip into the DAW.
    RAW mode: the recording. Two handles choose the part the effect is built from;
              they snap to syllable edges (hold Alt for free placement). Dragging in an
              empty spot draws a new selection. Double-click resets.
*/
class WaveformView : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    enum class Mode { fx, raw };

    explicit WaveformView (const Theme& theme);

    void setMode (Mode newMode);
    Mode getMode() const noexcept                   { return mode; }

    void setClip (std::shared_ptr<const RenderOutput> clip);
    void setTake (TakePtr take);
    void setSelection (Selection selection);
    void setSnapPoints (std::vector<double> starts, std::vector<double> ends);
    void setCurve (double curve);
    void setCurveEnabled (bool shouldShowCurve);
    void setPlayhead (double position01);           ///< < 0 hides it
    void setEmptyText (const juce::String& text);
    void setTagText (const juce::String& text);     ///< small label top-left
    void setInfoText (const juce::String& text);    ///< small label bottom-right
    void setBusy (bool isBusy);

    std::function<void (double)> onCurveChange;
    std::function<void()> onCurveGestureStart, onCurveGestureEnd;
    std::function<void (Selection)> onSelectionChange;
    std::function<void()> onSelectionReset;
    std::function<void (double)> onRawClick;   ///< RAW: a click without dragging, at position 0..1 (optional)
    std::function<void()> onDragOut;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    struct Overview
    {
        std::vector<float> peak;   // max |sample| per bin over all channels
        float maxPeak = 0.0f;
        void build (const juce::AudioBuffer<float>& audio, int start, int length, int bins);
        float valueAt (double u0, double u1) const;
    };

    enum class DragTarget { none, startHandle, endHandle, newSelection, curve, dragOut };

    juce::Rectangle<float> plotArea() const;
    float xFor (double u) const;
    double uFor (float x) const;
    float curveY (double u) const;
    juce::Point<float> curveHandle() const;
    double snap (double u, const std::vector<double>& points, bool allowSnap) const;
    double minSelectionLength() const;
    DragTarget targetAt (juce::Point<float> p) const;
    void updateCursor (DragTarget target);

    void paintFx (juce::Graphics&, juce::Rectangle<float> area);
    void paintRaw (juce::Graphics&, juce::Rectangle<float> area);
    void paintCurve (juce::Graphics&, juce::Rectangle<float> area);

    Theme theme;
    Mode mode = Mode::fx;

    std::shared_ptr<const RenderOutput> clip;
    TakePtr take;
    Overview fxOverview, rawOverview;
    Selection selection;
    std::vector<double> snapStarts, snapEnds;
    double curve = 0.0;
    bool curveEnabled = true;
    double playhead = -1.0;
    bool busy = false;
    juce::String emptyText, tagText, infoText;

    DragTarget dragTarget = DragTarget::none, hoverTarget = DragTarget::none;
    double dragAnchor = 0.0;
    bool dragOutStarted = false;
};

} // namespace vibe
