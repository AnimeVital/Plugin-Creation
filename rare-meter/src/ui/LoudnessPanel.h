#pragma once

#include "DesignTokens.h"
#include "dsp/LoudnessEngine.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <deque>
#include <functional>

namespace rare::ui
{

/**
 * Loudness & Dynamics Panel (SPEC section 2 + 8):
 * - Giant 2-meter-readable Integrated LUFS & True Peak Max readouts
 * - Momentary, Short-Term, LRA, PLR, PSR, Sample Peak cards
 * - Dual vertical LUFS & True Peak meters (smooth in Modern, segmented LED blocks in 8-bit)
 * - Scrollable/zoomable Loudness-over-time graph
 * - Reset & Auto-reset on DAW song start
 */
class LoudnessPanel : public juce::Component
{
public:
    LoudnessPanel();

    void setTokens (const DesignTokens& newTokens);
    void updateSnapshot (const rare::dsp::LoudnessSnapshot& snap,
                         double platformTargetLufs,
                         bool platformActive,
                         double platformCeilingDb);
    void clearHistory();

    void setAutoResetEnabled (bool enabled);

    std::function<void()> onResetClicked;
    std::function<void (bool)> onAutoResetToggled;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    struct GraphPoint
    {
        double momentary = -144.0;
        double shortTerm = -144.0;
        double integrated = -144.0;
    };

    void drawVerticalMeter (juce::Graphics& g,
                            juce::Rectangle<float> bounds,
                            double valueDb,
                            double minDb,
                            double maxDb,
                            const juce::String& label,
                            bool isTruePeak) const;

    DesignTokens tokens;
    rare::dsp::LoudnessSnapshot snapshot {};
    double targetLufs = -14.0;
    bool hasTarget = false;
    double ceilingDb = -1.0;

    std::deque<GraphPoint> history;
    static constexpr size_t kMaxHistoryPoints = 1800; // ~60s at 30 Hz
    int visiblePoints = 300; // zoomable 60..1800

    juce::TextButton resetBtn { "Reset" };
    juce::TextButton autoResetBtn { "Auto-Reset" };
};

} // namespace rare::ui
