#include "LoudnessPanel.h"
#include "RareLookAndFeel.h"
#include "themes/ModernTheme.h"
#include <algorithm>
#include <cmath>

namespace rare::ui
{

namespace
{
juce::String fmtLufs (double val, bool valid = true)
{
    if (! valid || val <= -100.0)
        return "-inf";
    return juce::String (val, 1);
}
} // namespace

LoudnessPanel::LoudnessPanel()
{
    tokens = makeModernTheme();

    resetBtn.onClick = [this]
    {
        clearHistory();
        if (onResetClicked)
            onResetClicked();
    };
    addAndMakeVisible (resetBtn);

    autoResetBtn.setClickingTogglesState (true);
    autoResetBtn.setToggleState (true, juce::dontSendNotification);
    autoResetBtn.onClick = [this]
    {
        if (onAutoResetToggled)
            onAutoResetToggled (autoResetBtn.getToggleState());
    };
    addAndMakeVisible (autoResetBtn);
}

void LoudnessPanel::setTokens (const DesignTokens& newTokens)
{
    tokens = newTokens;
    repaint();
}

void LoudnessPanel::setAutoResetEnabled (bool enabled)
{
    autoResetBtn.setToggleState (enabled, juce::dontSendNotification);
}

void LoudnessPanel::clearHistory()
{
    history.clear();
    repaint();
}

void LoudnessPanel::updateSnapshot (const rare::dsp::LoudnessSnapshot& snap,
                                    double platformTargetLufs,
                                    bool platformActive,
                                    double platformCeilingDb)
{
    snapshot = snap;
    targetLufs = platformTargetLufs;
    hasTarget = platformActive;
    ceilingDb = platformCeilingDb;

    history.push_back (GraphPoint { snap.momentaryLufs, snap.shortTermLufs, snap.integratedLufs });
    while (history.size() > kMaxHistoryPoints)
        history.pop_front();
}

void LoudnessPanel::resized()
{
    auto top = getLocalBounds().reduced (10, 6).removeFromTop (22);
    resetBtn.setBounds (top.removeFromRight (58));
    top.removeFromRight (4);
    autoResetBtn.setBounds (top.removeFromRight (84));
}

void LoudnessPanel::drawVerticalMeter (juce::Graphics& g,
                                       juce::Rectangle<float> bounds,
                                       double valueDb,
                                       double minDb,
                                       double maxDb,
                                       const juce::String& label,
                                       bool isTruePeak) const
{
    auto labelArea = bounds.removeFromBottom (16.0f);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.captionSize, true));
    g.drawText (label, labelArea.toNearestInt(), juce::Justification::centred);

    g.setColour (tokens.bgMeterWell);
    g.fillRect (bounds);
    g.setColour (tokens.border);
    g.drawRect (bounds, 1.0f);

    const float norm = static_cast<float> (std::clamp ((valueDb - minDb) / (maxDb - minDb), 0.0, 1.0));
    const auto inner = bounds.reduced (2.0f);

    auto colourForDb = [&] (double db) -> juce::Colour
    {
        if (isTruePeak)
        {
            if (db >= -0.1) return tokens.meterClip;
            if (db >= -1.0) return tokens.meterHot;
            return tokens.meterSafe;
        }
        if (db >= -8.0) return tokens.meterClip;
        if (db >= -14.0) return tokens.meterHot;
        if (db >= -23.0) return tokens.meterTarget;
        return tokens.meterSafe;
    };

    if (tokens.meterSegmented)
    {
        const float pitch = tokens.meterSegmentHeight + tokens.meterSegmentGap;
        const int numSegs = std::max (1, static_cast<int> (inner.getHeight() / pitch));
        const int litSegs = static_cast<int> (std::round (norm * static_cast<float> (numSegs)));

        for (int s = 0; s < numSegs; ++s)
        {
            const float frac = static_cast<float> (s) / static_cast<float> (numSegs);
            const double segDb = minDb + frac * (maxDb - minDb);
            const float y = inner.getBottom() - static_cast<float> (s + 1) * pitch;
            auto segRect = juce::Rectangle<float> (inner.getX(), y, inner.getWidth(), tokens.meterSegmentHeight);
            if (s < litSegs)
                g.setColour (colourForDb (segDb));
            else
                g.setColour (tokens.gridLine.withAlpha (0.4f));
            g.fillRect (segRect);
        }
    }
    else
    {
        const float fillH = inner.getHeight() * norm;
        if (fillH > 0.5f)
        {
            auto fillRect = inner.withTop (inner.getBottom() - fillH);
            juce::ColourGradient grad (tokens.meterSafe, inner.getX(), inner.getBottom(),
                                       tokens.meterClip, inner.getX(), inner.getY(), false);
            grad.addColour (0.55, tokens.meterTarget);
            grad.addColour (0.82, tokens.meterHot);
            g.setGradientFill (grad);
            g.fillRect (fillRect);
        }
    }
}

void LoudnessPanel::paint (juce::Graphics& g)
{
    RareLookAndFeel::drawPanelFrame (g, getLocalBounds().toFloat(), tokens);

    auto area = getLocalBounds().reduced (10, 6);
    auto header = area.removeFromTop (22);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.sectionTitleSize, true));
    g.drawText ("LOUDNESS (ITU-R BS.1770-4 / EBU R128)", header.withTrimmedRight (150), juce::Justification::centredLeft);

    area.removeFromTop (6);

    // Right column: Vertical meters (M, S, TP L, TP R)
    auto metersArea = area.removeFromRight (116);
    area.removeFromRight (8);

    const float mw = (static_cast<float> (metersArea.getWidth()) - 12.0f) / 4.0f;
    auto mf = metersArea.toFloat();
    drawVerticalMeter (g, mf.removeFromLeft (mw), snapshot.momentaryLufs, -54.0, 0.0, "M", false);
    mf.removeFromLeft (4.0f);
    drawVerticalMeter (g, mf.removeFromLeft (mw), snapshot.shortTermLufs, -54.0, 0.0, "S", false);
    mf.removeFromLeft (4.0f);
    drawVerticalMeter (g, mf.removeFromLeft (mw), snapshot.currentTruePeakLeftDbTP, -48.0, 3.0, "L", true);
    mf.removeFromLeft (4.0f);
    drawVerticalMeter (g, mf.removeFromLeft (mw), snapshot.currentTruePeakRightDbTP, -48.0, 3.0, "R", true);

    // Top-left hero cards: GIANT Integrated LUFS & True Peak Max (readable from 2m away!)
    auto heroRow = area.removeFromTop (76);
    const int heroW = (heroRow.getWidth() - 8) / 2;
    auto intBox = heroRow.removeFromLeft (heroW).toFloat();
    heroRow.removeFromLeft (8);
    auto tpBox = heroRow.toFloat();

    auto drawHeroCard = [&] (juce::Rectangle<float> box, const juce::String& title, const juce::String& value,
                             const juce::String& unit, juce::Colour accent, bool alert)
    {
        g.setColour (alert ? tokens.meterClip.withAlpha (0.22f) : tokens.bgPanelElevated);
        if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (box, 6.0f);
        else g.fillRect (box);

        g.setColour (alert ? tokens.meterClip : accent.withAlpha (0.65f));
        if (tokens.cornerRadius > 0.5f) g.drawRoundedRectangle (box, 6.0f, tokens.borderThickness);
        else g.drawRect (box, tokens.borderThickness);

        auto inner = box.toNearestInt().reduced (8, 4);
        g.setColour (tokens.textSecondary);
        g.setFont (tokens.makeFont (tokens.captionSize, true));
        g.drawText (title, inner.removeFromTop (14), juce::Justification::centredLeft);

        g.setColour (alert ? tokens.meterClip : tokens.textPrimary);
        g.setFont (tokens.makeNumericFont (tokens.heroReadoutSize, true));
        g.drawFittedText (value, inner.withTrimmedRight (36), juce::Justification::centredLeft, 1);

        g.setColour (accent);
        g.setFont (tokens.makeFont (tokens.captionSize, true));
        g.drawText (unit, inner.removeFromRight (36), juce::Justification::bottomRight);
    };

    drawHeroCard (intBox, "INTEGRATED", fmtLufs (snapshot.integratedLufs, snapshot.hasIntegrated), "LUFS",
                  tokens.accentPrimary, false);

    const bool tpAlert = snapshot.truePeakMaxDbTP > (hasTarget ? ceilingDb : -0.1);
    drawHeroCard (tpBox, "TRUE PEAK MAX", fmtLufs (snapshot.truePeakMaxDbTP), "dBTP",
                  tpAlert ? tokens.meterClip : tokens.meterSafe, tpAlert);

    area.removeFromTop (6);

    // Secondary metrics grid (2 rows x 3 cols): Momentary, Short-Term, LRA / PLR, PSR, Sample Peak
    auto gridArea = area.removeFromTop (84);
    const int colW = (gridArea.getWidth() - 12) / 3;
    const int rowH = (gridArea.getHeight() - 6) / 2;

    auto drawSmallMetric = [&] (juce::Rectangle<int> box, const juce::String& label, const juce::String& val, juce::Colour valCol)
    {
        g.setColour (tokens.bgPanelElevated.withAlpha (0.75f));
        if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (box.toFloat(), 5.0f);
        else g.fillRect (box);
        g.setColour (tokens.border.withAlpha (0.7f));
        g.drawRect (box, 1);

        auto in = box.reduced (6, 3);
        g.setColour (tokens.textMuted);
        g.setFont (tokens.makeFont (tokens.captionSize, true));
        g.drawText (label, in.removeFromTop (13), juce::Justification::centredLeft);

        g.setColour (valCol);
        g.setFont (tokens.makeNumericFont (tokens.metricValueSize, true));
        g.drawFittedText (val, in, juce::Justification::centredLeft, 1);
    };

    auto r1 = gridArea.removeFromTop (rowH);
    gridArea.removeFromTop (6);
    auto r2 = gridArea;

    drawSmallMetric (r1.removeFromLeft (colW), "MOMENTARY", fmtLufs (snapshot.momentaryLufs) + " LUFS", tokens.accentPrimary);
    r1.removeFromLeft (6);
    drawSmallMetric (r1.removeFromLeft (colW), "SHORT-TERM", fmtLufs (snapshot.shortTermLufs) + " LUFS", tokens.accentSecondary);
    r1.removeFromLeft (6);
    drawSmallMetric (r1, "LRA", juce::String (snapshot.loudnessRangeLu, 1) + " LU", tokens.textPrimary);

    drawSmallMetric (r2.removeFromLeft (colW), "PLR (DYN)", juce::String (snapshot.plrDb, 1) + " dB", tokens.meterTarget);
    r2.removeFromLeft (6);
    drawSmallMetric (r2.removeFromLeft (colW), "PSR (LIVE)", juce::String (snapshot.psrDb, 1) + " dB", tokens.meterSafe);
    r2.removeFromLeft (6);
    drawSmallMetric (r2, "SAMPLE PK", fmtLufs (snapshot.samplePeakMaxDbFS) + " dBFS", tokens.textSecondary);

    area.removeFromTop (8);

    // Bottom: Loudness-over-time graph (Momentary, Short-Term, Integrated, Target)
    if (area.getHeight() < 40)
        return;

    auto graphRect = area.toFloat();
    g.setColour (tokens.bgMeterWell);
    if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (graphRect, 5.0f);
    else g.fillRect (graphRect);
    g.setColour (tokens.border);
    g.drawRect (graphRect, 1.0f);

    auto lufsToY = [&] (double lufs) -> float
    {
        const double norm = std::clamp ((lufs + 48.0) / 48.0, 0.0, 1.0);
        return graphRect.getBottom() - static_cast<float> (norm) * graphRect.getHeight();
    };

    // Gridlines at -6, -14, -23, -36 LUFS
    g.setFont (tokens.makeNumericFont (9.5f, false));
    for (double db : { -6.0, -14.0, -23.0, -36.0 })
    {
        const float y = lufsToY (db);
        g.setColour (tokens.gridLine);
        g.drawHorizontalLine (static_cast<int> (y), graphRect.getX(), graphRect.getRight());
        g.setColour (tokens.textMuted);
        g.drawText (juce::String (static_cast<int> (db)), static_cast<int> (graphRect.getX()) + 4, static_cast<int> (y) - 11, 28, 12, juce::Justification::centredLeft);
    }

    // Platform target line when active
    if (hasTarget)
    {
        const float ty = lufsToY (targetLufs);
        g.setColour (tokens.accentPreview.withAlpha (0.85f));
        const float dashes[] = { 4.0f, 3.0f };
        g.drawDashedLine (juce::Line<float> (graphRect.getX(), ty, graphRect.getRight(), ty), dashes, 2, 1.4f);
    }

    if (history.size() >= 2)
    {
        const size_t count = std::min<size_t> (history.size(), static_cast<size_t> (visiblePoints));
        const size_t startIdx = history.size() - count;

        juce::Path momPath, stPath;
        bool momStarted = false, stStarted = false;

        for (size_t i = 0; i < count; ++i)
        {
            const auto& pt = history[startIdx + i];
            const float x = graphRect.getX() + (static_cast<float> (i) / static_cast<float> (std::max<size_t> (1, count - 1))) * graphRect.getWidth();

            if (pt.momentary > -65.0)
            {
                const float y = lufsToY (pt.momentary);
                if (! momStarted) { momPath.startNewSubPath (x, y); momStarted = true; }
                else momPath.lineTo (x, y);
            }
            if (pt.shortTerm > -65.0)
            {
                const float y = lufsToY (pt.shortTerm);
                if (! stStarted) { stPath.startNewSubPath (x, y); stStarted = true; }
                else stPath.lineTo (x, y);
            }
        }

        g.setColour (tokens.accentPrimary.withAlpha (0.45f));
        g.strokePath (momPath, juce::PathStrokeType (1.2f));
        g.setColour (tokens.accentSecondary);
        g.strokePath (stPath, juce::PathStrokeType (2.0f));
    }

    if (snapshot.hasIntegrated && snapshot.integratedLufs > -65.0)
    {
        const float iy = lufsToY (snapshot.integratedLufs);
        g.setColour (tokens.meterTarget);
        g.drawHorizontalLine (static_cast<int> (iy), graphRect.getX(), graphRect.getRight());
    }
}

void LoudnessPanel::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    const double scale = (wheel.deltaY > 0.0f) ? 0.8 : 1.25;
    visiblePoints = std::clamp (static_cast<int> (std::round (visiblePoints * scale)), 60, static_cast<int> (kMaxHistoryPoints));
    repaint();
}

} // namespace rare::ui
