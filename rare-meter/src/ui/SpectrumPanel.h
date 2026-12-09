#pragma once

#include "DesignTokens.h"
#include "dsp/ComparisonEngine.h"
#include "dsp/SpectrumAnalyzer.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>

namespace rare::ui
{

enum class SpectrumCompareView : int
{
    Overlay    = 0,
    SideBySide = 1,
    Difference = 2
};

/**
 * Spectrum Analyzer & Side-by-Side Comparison Panel (SPEC sections 3 & 7):
 * - FFT size (2K/4K/8K/16K), smoothing (Off, 1/6, 1/3 oct), slope tilt (0, 3, 4.5 dB/oct)
 * - Peak Hold, Average mode, Channel view (L+R, Mid, Side, L, R), optional Spectrogram
 * - Mix + Reference Overlay, Side-by-Side split, and smoothed Difference curve
 * - Plain-English tonal diagnostic pills
 * - Snapshot button to freeze Mix & Reference spectra for screenshots/content
 */
class SpectrumPanel : public juce::Component
{
public:
    SpectrumPanel();

    void setTokens (const DesignTokens& newTokens);

    void updateData (const rare::dsp::SpectrumAnalyzer& analyzer,
                     const rare::dsp::ComparisonResult* comparison);

    const rare::dsp::SpectrumConfig& getConfig() const noexcept { return config; }
    void setConfig (const rare::dsp::SpectrumConfig& newConfig);

    void toggleSnapshot();
    bool isSnapshotActive() const noexcept { return snapshotFrozen; }
    void clearSnapshot();

    std::function<void (const rare::dsp::SpectrumConfig&)> onConfigChanged;
    std::function<void()> onResetPeakAvg;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void drawSpectrumCurve (juce::Graphics& g,
                            juce::Rectangle<float> plot,
                            const std::array<float, rare::dsp::SpectrumAnalyzer::kNumDisplayBins>& dbCurve,
                            juce::Colour strokeCol,
                            juce::Colour fillCol,
                            float strokeWidth) const;

    void drawFrequencyGrid (juce::Graphics& g, juce::Rectangle<float> plot, float minDb, float maxDb) const;
    void drawSpectrogram (juce::Graphics& g, juce::Rectangle<float> plot) const;
    void drawDifferencePlot (juce::Graphics& g, juce::Rectangle<float> plot,
                             const std::array<float, rare::dsp::SpectrumAnalyzer::kNumDisplayBins>& diffDb) const;

    DesignTokens tokens;
    rare::dsp::SpectrumConfig config {};

    std::array<float, rare::dsp::SpectrumAnalyzer::kNumDisplayBins> mixDb {};
    std::array<float, rare::dsp::SpectrumAnalyzer::kNumDisplayBins> peakDb {};
    std::array<float, rare::dsp::SpectrumAnalyzer::kNumDisplayBins> avgDb {};
    const rare::dsp::SpectrumAnalyzer* lastAnalyzer = nullptr;

    rare::dsp::ComparisonResult comparison {};
    bool hasComparison = false;

    // Frozen snapshot state
    bool snapshotFrozen = false;
    std::array<float, rare::dsp::SpectrumAnalyzer::kNumDisplayBins> snapMixDb {};
    std::array<float, rare::dsp::SpectrumAnalyzer::kNumDisplayBins> snapRefDb {};
    bool snapHasRef = false;

    bool showPeakHold = true;
    bool showAverage = false;
    bool showSpectrogram = false;
    SpectrumCompareView compareView = SpectrumCompareView::Overlay;

    juce::ComboBox fftSizeBox;
    juce::ComboBox smoothBox;
    juce::ComboBox tiltBox;
    juce::ComboBox channelBox;
    juce::ComboBox compareViewBox;

    juce::TextButton peakBtn { "Peak" };
    juce::TextButton avgBtn { "Avg" };
    juce::TextButton specGramBtn { "Spectro" };
    juce::TextButton snapshotBtn { "Snapshot" };
    juce::TextButton clearPkBtn { "Clr" };
};

} // namespace rare::ui
