#pragma once

#include "DesignTokens.h"
#include "dsp/StereoAnalyzer.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <deque>
#include <vector>

namespace rare::ui
{

/**
 * Stereo Imaging Panel (SPEC section 3 + 7):
 * - Goniometer / Vectorscope (Lissajous) & Polar Stereo Field view
 * - Correlation meter (-1 to +1) + scrolling correlation history strip
 * - L/R Balance meter
 * - 4-band stereo width bars with side-by-side Reference width markers
 * - Mono-compatibility warning when low end (< 120 Hz) goes wide or out of phase
 */
class StereoPanel : public juce::Component
{
public:
    StereoPanel();

    void setTokens (const DesignTokens& newTokens);
    void updateData (const rare::dsp::StereoSnapshot& snap,
                     const rare::dsp::StereoPair* scopeSamples,
                     size_t numScopeSamples,
                     const std::array<double, 4>* refBandWidth);
    void clearHistory();

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    enum class ScopeMode { Lissajous, Polar };

    DesignTokens tokens;
    rare::dsp::StereoSnapshot snapshot {};
    std::array<double, 4> refWidth { 0.0, 0.0, 0.0, 0.0 };
    bool hasRefWidth = false;

    std::vector<rare::dsp::StereoPair> scopeRing;
    size_t scopeWritePos = 0;
    static constexpr size_t kScopeCapacity = 1024;

    std::deque<double> corrHistory;
    static constexpr size_t kCorrHistoryMax = 160;

    ScopeMode scopeMode = ScopeMode::Lissajous;
    juce::TextButton modeBtn { "Polar" };
};

} // namespace rare::ui
