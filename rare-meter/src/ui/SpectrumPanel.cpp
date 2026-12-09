#include "SpectrumPanel.h"
#include "RareLookAndFeel.h"
#include "themes/ModernTheme.h"
#include <algorithm>
#include <cmath>

namespace rare::ui
{

namespace
{
constexpr float kPlotMinDb = -90.0f;
constexpr float kPlotMaxDb = 6.0f;
} // namespace

SpectrumPanel::SpectrumPanel()
{
    tokens = makeModernTheme();
    mixDb.fill (-120.0f);
    peakDb.fill (-120.0f);
    avgDb.fill (-120.0f);
    snapMixDb.fill (-120.0f);
    snapRefDb.fill (-120.0f);

    fftSizeBox.addItem ("2K", 11);
    fftSizeBox.addItem ("4K", 12);
    fftSizeBox.addItem ("8K", 13);
    fftSizeBox.addItem ("16K", 14);
    fftSizeBox.setSelectedId (12, juce::dontSendNotification);
    fftSizeBox.onChange = [this]
    {
        config.fftOrder = fftSizeBox.getSelectedId();
        if (onConfigChanged) onConfigChanged (config);
    };
    addAndMakeVisible (fftSizeBox);

    smoothBox.addItem ("Off", 1);
    smoothBox.addItem ("1/6 Oct", 2);
    smoothBox.addItem ("1/3 Oct", 3);
    smoothBox.setSelectedId (3, juce::dontSendNotification);
    smoothBox.onChange = [this]
    {
        config.smoothing = static_cast<rare::dsp::SpectrumSmoothing> (smoothBox.getSelectedId() - 1);
        if (onConfigChanged) onConfigChanged (config);
    };
    addAndMakeVisible (smoothBox);

    tiltBox.addItem ("0 dB", 1);
    tiltBox.addItem ("3 dB/oct", 2);
    tiltBox.addItem ("4.5 dB", 3);
    tiltBox.setSelectedId (2, juce::dontSendNotification);
    tiltBox.onChange = [this]
    {
        const int id = tiltBox.getSelectedId();
        config.slopeTiltDbPerOct = (id == 1) ? 0.0 : ((id == 2) ? 3.0 : 4.5);
        if (onConfigChanged) onConfigChanged (config);
    };
    addAndMakeVisible (tiltBox);

    channelBox.addItem ("L+R", 1);
    channelBox.addItem ("Mid", 2);
    channelBox.addItem ("Side", 3);
    channelBox.addItem ("Left", 4);
    channelBox.addItem ("Right", 5);
    channelBox.setSelectedId (1, juce::dontSendNotification);
    channelBox.onChange = [this]
    {
        config.channelMode = static_cast<rare::dsp::SpectrumChannelMode> (channelBox.getSelectedId() - 1);
        if (onConfigChanged) onConfigChanged (config);
    };
    addAndMakeVisible (channelBox);

    compareViewBox.addItem ("Overlay", 1);
    compareViewBox.addItem ("Split", 2);
    compareViewBox.addItem ("Diff", 3);
    compareViewBox.setSelectedId (1, juce::dontSendNotification);
    compareViewBox.onChange = [this]
    {
        compareView = static_cast<SpectrumCompareView> (compareViewBox.getSelectedId() - 1);
        repaint();
    };
    addAndMakeVisible (compareViewBox);

    peakBtn.setClickingTogglesState (true);
    peakBtn.setToggleState (true, juce::dontSendNotification);
    peakBtn.onClick = [this] { showPeakHold = peakBtn.getToggleState(); repaint(); };
    addAndMakeVisible (peakBtn);

    avgBtn.setClickingTogglesState (true);
    avgBtn.setToggleState (false, juce::dontSendNotification);
    avgBtn.onClick = [this]
    {
        showAverage = avgBtn.getToggleState();
        config.averageMode = showAverage;
        if (onConfigChanged) onConfigChanged (config);
        repaint();
    };
    addAndMakeVisible (avgBtn);

    specGramBtn.setClickingTogglesState (true);
    specGramBtn.onClick = [this] { showSpectrogram = specGramBtn.getToggleState(); repaint(); };
    addAndMakeVisible (specGramBtn);

    snapshotBtn.setButtonText ("Snap");
    snapshotBtn.setClickingTogglesState (true);
    snapshotBtn.onClick = [this] { toggleSnapshot(); };
    addAndMakeVisible (snapshotBtn);

    clearPkBtn.onClick = [this]
    {
        if (onResetPeakAvg) onResetPeakAvg();
    };
    addAndMakeVisible (clearPkBtn);
}

void SpectrumPanel::setTokens (const DesignTokens& newTokens)
{
    tokens = newTokens;
    snapshotBtn.setColour (juce::TextButton::buttonOnColourId, tokens.accentSnapshot);
    avgBtn.setColour (juce::TextButton::buttonOnColourId, tokens.accentSecondary);
    repaint();
}

void SpectrumPanel::setConfig (const rare::dsp::SpectrumConfig& newConfig)
{
    config = newConfig;
    fftSizeBox.setSelectedId (std::clamp (config.fftOrder, 11, 14), juce::dontSendNotification);
    smoothBox.setSelectedId (static_cast<int> (config.smoothing) + 1, juce::dontSendNotification);
    tiltBox.setSelectedId (config.slopeTiltDbPerOct < 1.0 ? 1 : (config.slopeTiltDbPerOct < 4.0 ? 2 : 3), juce::dontSendNotification);
    channelBox.setSelectedId (static_cast<int> (config.channelMode) + 1, juce::dontSendNotification);
    avgBtn.setToggleState (config.averageMode, juce::dontSendNotification);
    showAverage = config.averageMode;
    repaint();
}

void SpectrumPanel::toggleSnapshot()
{
    if (! snapshotFrozen)
    {
        snapMixDb = mixDb;
        snapHasRef = hasComparison && comparison.valid;
        if (snapHasRef)
            snapRefDb = comparison.refSpectrumDb;
        snapshotFrozen = true;
    }
    else
    {
        snapshotFrozen = false;
    }
    snapshotBtn.setToggleState (snapshotFrozen, juce::dontSendNotification);
    repaint();
}

void SpectrumPanel::clearSnapshot()
{
    snapshotFrozen = false;
    snapshotBtn.setToggleState (false, juce::dontSendNotification);
    repaint();
}

void SpectrumPanel::updateData (const rare::dsp::SpectrumAnalyzer& analyzer,
                                const rare::dsp::ComparisonResult* comp)
{
    lastAnalyzer = &analyzer;
    mixDb = analyzer.getCurrentDb();
    peakDb = analyzer.getPeakHoldDb();
    avgDb = analyzer.getAverageDb();

    if (comp != nullptr && comp->valid)
    {
        comparison = *comp;
        hasComparison = true;
    }
    else
    {
        hasComparison = false;
    }
}

void SpectrumPanel::resized()
{
    auto top = getLocalBounds().reduced (10, 6).removeFromTop (22);
    // Generous non-truncating widths for every toolbar control!
    clearPkBtn.setBounds (top.removeFromRight (32));
    top.removeFromRight (3);
    snapshotBtn.setBounds (top.removeFromRight (48));
    top.removeFromRight (3);
    specGramBtn.setBounds (top.removeFromRight (58));
    top.removeFromRight (3);
    avgBtn.setBounds (top.removeFromRight (36));
    top.removeFromRight (3);
    peakBtn.setBounds (top.removeFromRight (44));
    top.removeFromRight (6);
    compareViewBox.setBounds (top.removeFromRight (74));
    top.removeFromRight (3);
    channelBox.setBounds (top.removeFromRight (56));
    top.removeFromRight (3);
    tiltBox.setBounds (top.removeFromRight (76));
    top.removeFromRight (3);
    smoothBox.setBounds (top.removeFromRight (72));
    top.removeFromRight (3);
    fftSizeBox.setBounds (top.removeFromRight (52));
}

void SpectrumPanel::drawFrequencyGrid (juce::Graphics& g, juce::Rectangle<float> plot, float minDb, float maxDb) const
{
    RareLookAndFeel::drawInstrumentWell (g, plot, tokens);

    const double freqTicks[] = { 30.0, 60.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 16000.0 };
    const char* freqLabels[] = { "30", "60", "100", "200", "500", "1k", "2k", "5k", "10k", "16k" };

    g.setFont (tokens.makeNumericFont (9.0f, false));
    for (int i = 0; i < 10; ++i)
    {
        const int bin = rare::dsp::SpectrumAnalyzer::frequencyToBinIndex (freqTicks[i]);
        const float x = plot.getX() + (static_cast<float> (bin) / static_cast<float> (rare::dsp::SpectrumAnalyzer::kNumDisplayBins - 1)) * plot.getWidth();
        g.setColour (tokens.gridLine.withAlpha (0.85f));
        g.drawVerticalLine (static_cast<int> (x), plot.getY() + 1.0f, plot.getBottom() - 1.0f);
        g.setColour (tokens.textMuted);
        g.drawText (freqLabels[i], static_cast<int> (x) - 14, static_cast<int> (plot.getBottom()) - 14, 28, 12, juce::Justification::centred);
    }

    const float stepDb = (maxDb - minDb <= 36.0f) ? 6.0f : 12.0f;
    for (float db = std::ceil (minDb / stepDb) * stepDb; db <= maxDb; db += stepDb)
    {
        const float norm = (db - minDb) / (maxDb - minDb);
        const float y = plot.getBottom() - norm * plot.getHeight();
        g.setColour (std::abs (db) < 0.1f ? tokens.border.brighter (0.35f) : tokens.gridLine.withAlpha (0.75f));
        g.drawHorizontalLine (static_cast<int> (y), plot.getX() + 1.0f, plot.getRight() - 1.0f);
        g.setColour (tokens.textMuted);
        g.drawText (juce::String (static_cast<int> (db)), static_cast<int> (plot.getX()) + 4, static_cast<int> (y) - 10, 28, 11, juce::Justification::centredLeft);
    }
}

void SpectrumPanel::drawSpectrumCurve (juce::Graphics& g,
                                       juce::Rectangle<float> plot,
                                       const std::array<float, rare::dsp::SpectrumAnalyzer::kNumDisplayBins>& dbCurve,
                                       juce::Colour strokeCol,
                                       juce::Colour fillCol,
                                       float strokeWidth) const
{
    constexpr int N = rare::dsp::SpectrumAnalyzer::kNumDisplayBins;
    auto yForDb = [&] (float db) -> float
    {
        const float norm = std::clamp ((db - kPlotMinDb) / (kPlotMaxDb - kPlotMinDb), 0.0f, 1.0f);
        return plot.getBottom() - norm * plot.getHeight();
    };

    if (tokens.steppedCurves)
    {
        // Iconic 8-bit Segmented Arcade LED Spectrum Columns!
        constexpr int numBars = 44;
        const float barW = plot.getWidth() / static_cast<float> (numBars);
        const float brickPitch = 6.0f;
        const float brickH = 4.0f;
        const bool isLineOnly = fillCol.isTransparent();

        for (int b = 0; b < numBars; ++b)
        {
            const int i0 = (b * N) / numBars;
            const int i1 = std::min (N, ((b + 1) * N) / numBars);
            float maxVal = kPlotMinDb;
            for (int i = i0; i < i1; ++i)
                maxVal = std::max (maxVal, dbCurve[static_cast<size_t> (i)]);

            const float y = yForDb (maxVal);
            const float x = plot.getX() + static_cast<float> (b) * barW + 1.5f;
            const float w = std::max (2.0f, barW - 3.0f);

            if (isLineOnly)
            {
                // Floating pixel peak-hold / reference cap brick
                g.setColour (strokeCol);
                g.fillRect (x, y, w, std::max (2.5f, strokeWidth + 1.0f));
            }
            else
            {
                const int numBricks = static_cast<int> ((plot.getBottom() - y) / brickPitch);
                for (int k = 0; k < numBricks; ++k)
                {
                    const float by = plot.getBottom() - static_cast<float> (k + 1) * brickPitch;
                    const float heightFrac = (plot.getBottom() - by) / std::max (1.0f, plot.getHeight());
                    const auto brickCol = strokeCol.withAlpha (0.28f + 0.55f * heightFrac);
                    g.setColour (brickCol);
                    g.fillRect (x, by, w, brickH);
                }
                // Bright illuminated top pixel cap
                if (numBricks > 0)
                {
                    g.setColour (strokeCol);
                    g.fillRect (x, y, w, 2.5f);
                }
            }
        }
        return;
    }

    juce::Path strokePath;
    juce::Path fillPath;
    for (int i = 0; i < N; ++i)
    {
        const float x = plot.getX() + (static_cast<float> (i) / static_cast<float> (N - 1)) * plot.getWidth();
        const float y = yForDb (dbCurve[static_cast<size_t> (i)]);
        if (i == 0)
        {
            strokePath.startNewSubPath (x, y);
            fillPath.startNewSubPath (x, plot.getBottom());
            fillPath.lineTo (x, y);
        }
        else
        {
            strokePath.lineTo (x, y);
            fillPath.lineTo (x, y);
        }
    }
    fillPath.lineTo (plot.getRight(), plot.getBottom());
    fillPath.closeSubPath();

    if (! fillCol.isTransparent())
    {
        juce::ColourGradient grad (strokeCol.withAlpha (0.32f), plot.getX(), plot.getY(),
                                   strokeCol.withAlpha (0.02f), plot.getX(), plot.getBottom(), false);
        g.setGradientFill (grad);
        g.fillPath (fillPath);
    }

    // Subtle luminous phosphor glow pass behind the crisp vector curve
    if (tokens.crtGlow && strokeWidth >= 1.7f)
    {
        g.setColour (strokeCol.withAlpha (0.22f));
        g.strokePath (strokePath, juce::PathStrokeType (strokeWidth + 3.5f));
    }

    g.setColour (strokeCol);
    g.strokePath (strokePath, juce::PathStrokeType (strokeWidth));
}

void SpectrumPanel::drawSpectrogram (juce::Graphics& g, juce::Rectangle<float> plot) const
{
    if (lastAnalyzer == nullptr)
        return;

    const int rows = lastAnalyzer->getSpectrogramValidRows();
    if (rows <= 0)
        return;

    constexpr int cols = 64;
    constexpr int N = rare::dsp::SpectrumAnalyzer::kNumDisplayBins;
    const float cellW = plot.getWidth() / static_cast<float> (cols);
    const float cellH = plot.getHeight() / static_cast<float> (rare::dsp::SpectrumAnalyzer::kSpectrogramRows);

    for (int r = 0; r < rows; ++r)
    {
        const auto& rowData = lastAnalyzer->getSpectrogramRow (r);
        const float y = plot.getY() + static_cast<float> (r) * cellH;
        for (int c = 0; c < cols; ++c)
        {
            const int binIdx = (c * N) / cols;
            const float norm = std::clamp ((rowData[static_cast<size_t> (binIdx)] - kPlotMinDb) / (kPlotMaxDb - kPlotMinDb), 0.0f, 1.0f);
            if (norm < 0.05f)
                continue;

            const juce::Colour col = tokens.accentPrimary.interpolatedWith (tokens.accentReference, norm)
                                                         .withAlpha (std::clamp (norm * 0.85f, 0.0f, 0.85f));
            g.setColour (col);
            g.fillRect (plot.getX() + static_cast<float> (c) * cellW, y, cellW + 0.5f, cellH + 0.5f);
        }
    }
}

void SpectrumPanel::drawDifferencePlot (juce::Graphics& g, juce::Rectangle<float> plot,
                                        const std::array<float, rare::dsp::SpectrumAnalyzer::kNumDisplayBins>& diffDb) const
{
    drawFrequencyGrid (g, plot, -15.0f, 15.0f);

    const float zeroY = plot.getCentreY();
    constexpr int N = rare::dsp::SpectrumAnalyzer::kNumDisplayBins;

    juce::Path curve;
    for (int i = 0; i < N; ++i)
    {
        const float x = plot.getX() + (static_cast<float> (i) / static_cast<float> (N - 1)) * plot.getWidth();
        const float d = std::clamp (diffDb[static_cast<size_t> (i)], -15.0f, 15.0f);
        const float y = zeroY - (d / 15.0f) * (plot.getHeight() * 0.5f);
        if (i == 0) curve.startNewSubPath (x, y);
        else curve.lineTo (x, y);

        if (std::abs (d) > 0.25f)
        {
            g.setColour ((d > 0.0f ? tokens.diffPlus : tokens.diffMinus).withAlpha (0.34f));
            const float stepX = std::max (1.5f, plot.getWidth() / static_cast<float> (N));
            g.fillRect (x, std::min (zeroY, y), stepX, std::abs (y - zeroY));
        }
    }

    g.setColour (tokens.textPrimary);
    g.strokePath (curve, juce::PathStrokeType (2.0f));
}

void SpectrumPanel::paint (juce::Graphics& g)
{
    RareLookAndFeel::drawPanelFrame (g, getLocalBounds().toFloat(), tokens);

    auto area = getLocalBounds().reduced (10, 6);
    auto header = area.removeFromTop (22);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.sectionTitleSize, true));
    g.drawText ("SPECTRUM", header.withTrimmedRight (590), juce::Justification::centredLeft);

    area.removeFromTop (6);

    // Bottom plain-English tonal diagnostic pills with directional arrows
    if (hasComparison && ! comparison.insights.empty())
    {
        auto insightRow = area.removeFromBottom (22);
        area.removeFromBottom (5);
        int x = insightRow.getX();
        const int maxItems = std::min<int> (3, static_cast<int> (comparison.insights.size()));
        g.setFont (tokens.makeFont (tokens.captionSize, true));

        for (int i = 0; i < maxItems; ++i)
        {
            const auto& ins = comparison.insights[static_cast<size_t> (i)];
            const juce::String prefix = (ins.deltaDb > 0.0) ? "+ " : "- ";
            const juce::String text = prefix + juce::String (ins.message);
            const int pillW = std::min (265, static_cast<int> (std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text))) + 18);
            if (x + pillW > insightRow.getRight())
                break;

            auto pill = juce::Rectangle<int> (x, insightRow.getY(), pillW, insightRow.getHeight()).toFloat();
            const auto col = (ins.deltaDb > 0.0) ? tokens.diffPlus : tokens.diffMinus;
            g.setColour (col.withAlpha (0.16f));
            if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (pill, 5.0f);
            else g.fillRect (pill);
            g.setColour (col.withAlpha (0.85f));
            if (tokens.cornerRadius > 0.5f) g.drawRoundedRectangle (pill, 5.0f, 1.0f);
            else g.drawRect (pill, 1.0f);
            g.drawText (text, pill.toNearestInt(), juce::Justification::centred);
            x += pillW + 6;
        }
    }

    auto plot = area.toFloat();
    if (plot.getHeight() < 40.0f)
        return;

    if (hasComparison && compareView == SpectrumCompareView::Difference)
    {
        drawDifferencePlot (g, plot, comparison.differenceDb);
    }
    else if (hasComparison && compareView == SpectrumCompareView::SideBySide)
    {
        const float halfW = (plot.getWidth() - 6.0f) * 0.5f;
        auto leftPlot = plot.withWidth (halfW);
        auto rightPlot = plot.withLeft (plot.getX() + halfW + 6.0f);

        drawFrequencyGrid (g, leftPlot, kPlotMinDb, kPlotMaxDb);
        drawSpectrumCurve (g, leftPlot, mixDb, tokens.accentPrimary, tokens.accentPrimary.withAlpha (0.24f), 2.0f);
        g.setColour (tokens.accentPrimary);
        g.setFont (tokens.makeFont (tokens.captionSize, true));
        g.drawText ("MIX (A)", leftPlot.toNearestInt().reduced (6, 4), juce::Justification::topRight);

        drawFrequencyGrid (g, rightPlot, kPlotMinDb, kPlotMaxDb);
        drawSpectrumCurve (g, rightPlot, comparison.refSpectrumDb, tokens.accentReference, tokens.accentReference.withAlpha (0.24f), 2.0f);
        g.setColour (tokens.accentReference);
        g.drawText ("REFERENCE (B)", rightPlot.toNearestInt().reduced (6, 4), juce::Justification::topRight);
    }
    else
    {
        drawFrequencyGrid (g, plot, kPlotMinDb, kPlotMaxDb);

        if (showSpectrogram)
            drawSpectrogram (g, plot);

        if (hasComparison)
        {
            // In 8-bit mode draw Reference as bright magenta level caps so Mix LED bricks stay crystal clear!
            drawSpectrumCurve (g, plot, comparison.refSpectrumDb,
                               tokens.accentReference,
                               tokens.steppedCurves ? juce::Colours::transparentBlack : tokens.accentReference.withAlpha (0.14f),
                               1.8f);
        }

        if (snapshotFrozen)
        {
            drawSpectrumCurve (g, plot, snapMixDb, tokens.accentSnapshot, juce::Colours::transparentBlack, 1.5f);
            if (snapHasRef)
                drawSpectrumCurve (g, plot, snapRefDb, tokens.accentReference.withAlpha (0.55f), juce::Colours::transparentBlack, 1.2f);
        }

        if (showPeakHold)
            drawSpectrumCurve (g, plot, peakDb, tokens.accentPrimary.withAlpha (0.50f), juce::Colours::transparentBlack, 1.1f);
        if (showAverage)
            drawSpectrumCurve (g, plot, avgDb, tokens.accentSecondary, juce::Colours::transparentBlack, 1.6f);

        drawSpectrumCurve (g, plot, mixDb, tokens.accentPrimary, tokens.accentPrimary.withAlpha (0.24f), 2.1f);

        // Clean color-coded top-right legend pill
        auto leg = plot.toNearestInt().reduced (8, 5);
        g.setFont (tokens.makeFont (9.5f, true));
        int lx = leg.getRight();
        auto drawLegendDot = [&] (const juce::String& name, juce::Colour c)
        {
            const int tw = static_cast<int> (std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name))) + 14;
            lx -= tw;
            g.setColour (c);
            g.fillRect (lx, leg.getY() + 3, 7, 7);
            g.setColour (tokens.textSecondary);
            g.drawText (name, lx + 10, leg.getY(), tw - 10, 13, juce::Justification::centredLeft);
            lx -= 6;
        };

        if (snapshotFrozen) drawLegendDot ("SNAP", tokens.accentSnapshot);
        if (hasComparison)  drawLegendDot ("REF (B)", tokens.accentReference);
        drawLegendDot ("MIX (A)", tokens.accentPrimary);
    }
}

} // namespace rare::ui
