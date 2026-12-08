#pragma once

#include "DesignTokens.h"
#include "dsp/LoudnessEngine.h"
#include "dsp/ReferencePlayer.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>

namespace rare::ui
{

struct MixTimelineBucket
{
    float minPeak = 0.0f;
    float maxPeak = 0.0f;
    float momentaryLufs = -144.0f;
    float shortTermLufs = -144.0f;
    bool populated = false;
};

/**
 * Top-of-window Timeline View (SPEC section 6):
 * - Stacked waveform overview of Your Mix (fills in over DAW passes) and Reference (full from file).
 * - Shared playhead cursor on both lanes.
 * - Overlaid Loudness lines (Momentary, Short-Term, Integrated).
 * - Click/drag on the reference waveform adjusts the reference offset.
 */
class TimelineComponent : public juce::Component
{
public:
    static constexpr double kBucketsPerSec = 20.0; // 50 ms buckets

    TimelineComponent();

    void setTokens (const DesignTokens& newTokens);
    void setReferenceData (std::shared_ptr<const rare::dsp::ReferenceTrackData> data,
                           double offsetSec,
                           double mixDropSec,
                           double refDropSec);
    void setPlayhead (double dawTimeSec, bool isPlaying, double integratedLufs, bool hasIntegrated);
    void ingestMixSample (double dawTimeSec, float minPeak, float maxPeak, double momentaryLufs, double shortTermLufs);
    void clearMixHistory();

    void setShowLoudnessOverlay (bool show) { showLoudnessOverlay = show; repaint(); }
    bool getShowLoudnessOverlay() const noexcept { return showLoudnessOverlay; }

    std::function<void (double newOffsetSec)> onOffsetChanged;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    juce::Rectangle<float> getMixLaneBounds() const;
    juce::Rectangle<float> getRefLaneBounds() const;
    double getVisibleDurationSec() const noexcept;
    double getViewStartSec() const noexcept;

    DesignTokens tokens;
    std::vector<MixTimelineBucket> mixBuckets;
    std::shared_ptr<const rare::dsp::ReferenceTrackData> refData;

    double playheadSec = 0.0;
    bool playing = false;
    double integratedLufs = -144.0;
    bool hasIntegrated = false;
    double refOffsetSec = 0.0;
    double mixDropMarkerSec = -1.0;
    double refDropMarkerSec = -1.0;

    double zoomWindowSec = 180.0; // visible window length in seconds
    double scrollStartSec = 0.0;
    bool autoFollow = true;
    bool showLoudnessOverlay = true;

    bool draggingRefOffset = false;
    float dragStartX = 0.0f;
    double dragInitialOffsetSec = 0.0;

    juce::TextButton overlayToggle { "LUFS Overlay" };
    juce::TextButton zoomInBtn { "+" };
    juce::TextButton zoomOutBtn { "-" };
};

} // namespace rare::ui
