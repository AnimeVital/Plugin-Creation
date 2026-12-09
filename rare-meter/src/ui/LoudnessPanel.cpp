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
    resetBtn.setBounds (top.removeFromRight (56));
    top.removeFromRight (4);
    autoResetBtn.setBounds (top.removeFromRight (88));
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

    RareLookAndFeel::drawInstrumentWell (g, bounds, tokens);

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
            {
                const auto c = colourForDb (segDb);
                g.setColour (c);
                g.fillRect (segRect);
                // Bright pixel highlight on top row of each lit LED brick
                g.setColour (juce::Colours::white.withAlpha (0.28f));
                g.fillRect (segRect.withHeight (1.0f));
            }
            else
            {
                g.setColour (tokens.gridLine.withAlpha (0.38f));
                g.fillRect (segRect);
            }
        }
    }
    else
    {
        // Subtle recessed tick marks inside the Modern well
        g.setColour (tokens.gridLine.withAlpha (0.45f));
        for (double tick : { -6.0, -14.0, -23.0, -36.0 })
        {
            const float tn = static_cast<float> (std::clamp ((tick - minDb) / (maxDb - minDb), 0.0, 1.0));
            const float ty = inner.getBottom() - tn * inner.getHeight();
            g.drawHorizontalLine (static_cast<int> (ty), inner.getX(), inner.getRight());
        }

        const float fillH = inner.getHeight() * norm;
        if (fillH > 0.5f)
        {
            auto fillRect = inner.withTop (inner.getBottom() - fillH);
            juce::ColourGradient grad (tokens.meterSafe, inner.getX(), inner.getBottom(),
                                       tokens.meterClip, inner.getX(), inner.getY(), false);
            grad.addColour (0.52, tokens.meterTarget);
            grad.addColour (0.80, tokens.meterHot);
            g.setGradientFill (grad);
            g.fillRect (fillRect);

            // Luminous top peak cap
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillRect (fillRect.withHeight (2.0f));
        }
    }

    // Glowing Target Marker Notch (e.g. -14 LUFS or ceiling)
    const double markerDb = isTruePeak ? (hasTarget ? ceilingDb : -1.0) : (hasTarget ? targetLufs : -14.0);
    const float mNorm = static_cast<float> (std::clamp ((markerDb - minDb) / (maxDb - minDb), 0.0, 1.0));
    const float my = inner.getBottom() - mNorm * inner.getHeight();
    g.setColour (tokens.accentPreview);
    g.fillRect (bounds.getX() - 1.0f, my - 1.0f, bounds.getWidth() + 2.0f, 2.0f);
}

void LoudnessPanel::paint (juce::Graphics& g)
{
    RareLookAndFeel::drawPanelFrame (g, getLocalBounds().toFloat(), tokens);

    auto area = getLocalBounds().reduced (10, 6);
    auto header = area.removeFromTop (22);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.sectionTitleSize, true));
    g.drawText ("LOUDNESS  |  ITU-R BS.1770-4 / EBU R128", header.withTrimmedRight (156), juce::Justification::centredLeft);

    area.removeFromTop (6);

    // Right column: Calibrated Vertical Meter Bank (M | S | dB SCALE | L | R)
    auto metersArea = area.removeFromRight (146);
    area.removeFromRight (10);

    auto mf = metersArea.toFloat();
    const float rulerW = 28.0f;
    const float barW = (mf.getWidth() - rulerW - 12.0f) / 4.0f;

    drawVerticalMeter (g, mf.removeFromLeft (barW), snapshot.momentaryLufs, -54.0, 0.0, "M", false);
    mf.removeFromLeft (4.0f);
    drawVerticalMeter (g, mf.removeFromLeft (barW), snapshot.shortTermLufs, -54.0, 0.0, "S", false);
    mf.removeFromLeft (2.0f);

    // Printed Calibrated dB / LUFS Scale Ruler between Loudness and True Peak pairs!
    auto ruler = mf.removeFromLeft (rulerW).withTrimmedBottom (16.0f);
    g.setFont (tokens.makeNumericFont (8.5f, false));
    for (double db : { 0.0, -6.0, -14.0, -23.0, -36.0, -48.0 })
    {
        const float norm = static_cast<float> (std::clamp ((db + 54.0) / 54.0, 0.0, 1.0));
        const float y = ruler.getBottom() - norm * ruler.getHeight();
        g.setColour (std::abs (db - (-14.0)) < 0.5 ? tokens.accentPreview : tokens.textMuted);
        g.drawText (juce::String (static_cast<int> (db)),
                    static_cast<int> (ruler.getX()), static_cast<int> (y) - 6,
                    static_cast<int> (ruler.getWidth()), 12, juce::Justification::centred);
    }

    mf.removeFromLeft (2.0f);
    drawVerticalMeter (g, mf.removeFromLeft (barW), snapshot.currentTruePeakLeftDbTP, -48.0, 3.0, "TP L", true);
    mf.removeFromLeft (4.0f);
    drawVerticalMeter (g, mf.removeFromLeft (barW), snapshot.currentTruePeakRightDbTP, -48.0, 3.0, "TP R", true);

    // Top-left hero cards: GIANT 2m-readable Integrated LUFS & True Peak Max with ambient glow + status pill!
    auto heroRow = area.removeFromTop (84);
    const int heroW = (heroRow.getWidth() - 8) / 2;
    auto intBox = heroRow.removeFromLeft (heroW).toFloat();
    heroRow.removeFromLeft (8);
    auto tpBox = heroRow.toFloat();

    auto drawHeroCard = [&] (juce::Rectangle<float> box,
                             const juce::String& title,
                             const juce::String& value,
                             const juce::String& unit,
                             const juce::String& statusBadge,
                             juce::Colour accent,
                             bool alert)
    {
        const auto glowCol = alert ? tokens.meterClip : accent;

        // Deep surface + radial ambient glow from top-right corner
        g.setColour (alert ? tokens.meterClip.withAlpha (0.20f) : tokens.bgMeterWell);
        if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (box, 8.0f);
        else g.fillRect (box);

        juce::ColourGradient ambient (glowCol.withAlpha (alert ? 0.28f : 0.14f), box.getRight(), box.getY(),
                                      juce::Colours::transparentBlack, box.getX(), box.getBottom(), true);
        g.setGradientFill (ambient);
        if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (box, 8.0f);
        else g.fillRect (box);

        // Luminous top accent bar
        g.setColour (glowCol);
        g.fillRect (box.getX() + (tokens.cornerRadius > 0.5f ? 6.0f : 0.0f),
                    box.getY(),
                    box.getWidth() - (tokens.cornerRadius > 0.5f ? 12.0f : 0.0f),
                    2.5f);

        g.setColour (glowCol.withAlpha (alert ? 0.95f : 0.55f));
        if (tokens.cornerRadius > 0.5f) g.drawRoundedRectangle (box.reduced (0.5f), 8.0f, 1.0f);
        else g.drawRect (box, 1.5f);

        auto inner = box.toNearestInt().reduced (10, 6);
        auto topLine = inner.removeFromTop (15);

        g.setColour (tokens.textSecondary);
        g.setFont (tokens.makeFont (tokens.captionSize, true));
        g.drawText (title, topLine.withTrimmedRight (76), juce::Justification::centredLeft);

        // Status pill top-right
        auto pill = topLine.removeFromRight (74).toFloat();
        g.setColour (glowCol.withAlpha (0.18f));
        if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (pill, 3.0f);
        else g.fillRect (pill);
        g.setColour (glowCol);
        g.setFont (tokens.makeFont (8.5f, true));
        g.drawText (statusBadge, pill.toNearestInt(), juce::Justification::centred);

        // Giant glowing hero value
        auto valRect = inner.withTrimmedRight (42);
        if (tokens.crtGlow)
        {
            g.setColour (glowCol.withAlpha (0.26f));
            g.setFont (tokens.makeNumericFont (tokens.heroReadoutSize, true));
            g.drawFittedText (value, valRect.translated (0, 1), juce::Justification::centredLeft, 1);
        }
        g.setColour (alert ? tokens.meterClip.brighter (0.25f) : tokens.textPrimary);
        g.setFont (tokens.makeNumericFont (tokens.heroReadoutSize, true));
        g.drawFittedText (value, valRect, juce::Justification::centredLeft, 1);

        g.setColour (glowCol);
        g.setFont (tokens.makeFont (tokens.bodySize, true));
        g.drawText (unit, inner.removeFromRight (42), juce::Justification::bottomRight);
    };

    juce::String intStatus = "IDLE";
    if (snapshot.hasIntegrated)
    {
        const double refTarget = hasTarget ? targetLufs : -14.0;
        const double diff = snapshot.integratedLufs - refTarget;
        if (std::abs (diff) <= 0.8) intStatus = "ON TARGET";
        else if (diff > 0.8) intStatus = "+" + juce::String (diff, 1) + " LU";
        else intStatus = juce::String (diff, 1) + " LU";
    }

    drawHeroCard (intBox, "INTEGRATED", fmtLufs (snapshot.integratedLufs, snapshot.hasIntegrated), "LUFS",
                  intStatus, tokens.accentPrimary, false);

    const double tpLimit = hasTarget ? ceilingDb : -1.0;
    const bool tpAlert = snapshot.truePeakMaxDbTP > tpLimit;
    const juce::String tpStatus = (snapshot.truePeakMaxDbTP <= -100.0)
        ? "IDLE"
        : (snapshot.truePeakMaxDbTP > 0.0 ? "CLIPPING!" : (tpAlert ? "OVER CEIL" : "HEADROOM OK"));

    drawHeroCard (tpBox, "TRUE PEAK MAX", fmtLufs (snapshot.truePeakMaxDbTP), "dBTP",
                  tpStatus, tpAlert ? tokens.meterClip : tokens.meterSafe, tpAlert);

    area.removeFromTop (6);

    // Secondary metrics grid (2 rows x 3 cols) with colored left accent strips
    auto gridArea = area.removeFromTop (84);
    const int colW = (gridArea.getWidth() - 12) / 3;
    const int rowH = (gridArea.getHeight() - 6) / 2;

    auto drawSmallMetric = [&] (juce::Rectangle<int> box, const juce::String& label, const juce::String& val, juce::Colour accent)
    {
        auto bf = box.toFloat();
        g.setColour (tokens.bgPanelElevated.withAlpha (0.85f));
        if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (bf, 5.0f);
        else g.fillRect (bf);
        g.setColour (tokens.border.withAlpha (0.75f));
        if (tokens.cornerRadius > 0.5f) g.drawRoundedRectangle (bf, 5.0f, 1.0f);
        else g.drawRect (bf, 1.0f);

        // Left colored accent indicator bar
        g.setColour (accent);
        g.fillRect (bf.getX(), bf.getY() + 4.0f, 3.0f, bf.getHeight() - 8.0f);

        auto in = box.reduced (8, 3);
        g.setColour (tokens.textMuted);
        g.setFont (tokens.makeFont (tokens.captionSize - 0.5f, true));
        g.drawText (label, in.removeFromTop (13), juce::Justification::centredLeft);

        g.setColour (tokens.textPrimary);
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
    drawSmallMetric (r1, "LOUDNESS RANGE", juce::String (snapshot.loudnessRangeLu, 1) + " LU", tokens.meterTarget);

    drawSmallMetric (r2.removeFromLeft (colW), "PLR (DYNAMICS)", juce::String (snapshot.plrDb, 1) + " dB", tokens.meterSafe);
    r2.removeFromLeft (6);
    drawSmallMetric (r2.removeFromLeft (colW), "PSR (LIVE)", juce::String (snapshot.psrDb, 1) + " dB", tokens.accentPreview);
    r2.removeFromLeft (6);
    drawSmallMetric (r2, "SAMPLE PEAK", fmtLufs (snapshot.samplePeakMaxDbFS) + " dBFS", tokens.textSecondary);

    area.removeFromTop (8);

    // Bottom: Luminous Loudness-over-time Graph
    if (area.getHeight() < 36)
        return;

    auto graphRect = area.toFloat();
    RareLookAndFeel::drawInstrumentWell (g, graphRect, tokens);

    auto lufsToY = [&] (double lufs) -> float
    {
        const double norm = std::clamp ((lufs + 48.0) / 48.0, 0.0, 1.0);
        return graphRect.getBottom() - static_cast<float> (norm) * graphRect.getHeight();
    };

    g.setFont (tokens.makeNumericFont (9.0f, false));
    for (double db : { -6.0, -14.0, -23.0, -36.0 })
    {
        const float y = lufsToY (db);
        g.setColour (tokens.gridLine);
        g.drawHorizontalLine (static_cast<int> (y), graphRect.getX() + 1.0f, graphRect.getRight() - 1.0f);
        g.setColour (tokens.textMuted);
        g.drawText (juce::String (static_cast<int> (db)), static_cast<int> (graphRect.getX()) + 4, static_cast<int> (y) - 10, 26, 11, juce::Justification::centredLeft);
    }

    if (history.size() >= 2)
    {
        const size_t count = std::min<size_t> (history.size(), static_cast<size_t> (visiblePoints));
        const size_t startIdx = history.size() - count;

        juce::Path momPath, stPath, stFill;
        bool momStarted = false, stStarted = false;
        float firstStX = graphRect.getX(), lastStX = graphRect.getX();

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
                if (! stStarted)
                {
                    stPath.startNewSubPath (x, y);
                    stFill.startNewSubPath (x, graphRect.getBottom());
                    stFill.lineTo (x, y);
                    firstStX = x;
                    stStarted = true;
                }
                else
                {
                    stPath.lineTo (x, y);
                    stFill.lineTo (x, y);
                }
                lastStX = x;
            }
        }

        if (stStarted)
        {
            stFill.lineTo (lastStX, graphRect.getBottom());
            stFill.lineTo (firstStX, graphRect.getBottom());
            stFill.closeSubPath();

            juce::ColourGradient fillGrad (tokens.accentSecondary.withAlpha (0.28f), graphRect.getX(), graphRect.getY(),
                                           tokens.accentSecondary.withAlpha (0.02f), graphRect.getX(), graphRect.getBottom(), false);
            g.setGradientFill (fillGrad);
            g.fillPath (stFill);
        }

        g.setColour (tokens.accentPrimary.withAlpha (0.50f));
        g.strokePath (momPath, juce::PathStrokeType (1.2f));
        g.setColour (tokens.accentSecondary);
        g.strokePath (stPath, juce::PathStrokeType (2.0f));
    }

    if (hasTarget)
    {
        const float ty = lufsToY (targetLufs);
        g.setColour (tokens.accentPreview.withAlpha (0.9f));
        const float dashes[] = { 4.0f, 3.0f };
        g.drawDashedLine (juce::Line<float> (graphRect.getX(), ty, graphRect.getRight(), ty), dashes, 2, 1.4f);

        auto tPill = juce::Rectangle<float> (graphRect.getRight() - 58.0f, std::max (graphRect.getY() + 2.0f, ty - 15.0f), 54.0f, 13.0f);
        g.setColour (tokens.accentPreview);
        g.fillRect (tPill);
        g.setColour (tokens.bgCanvas);
        g.setFont (tokens.makeNumericFont (8.5f, true));
        g.drawText ("TGT " + juce::String (targetLufs, 0), tPill.toNearestInt(), juce::Justification::centred);
    }

    if (snapshot.hasIntegrated && snapshot.integratedLufs > -65.0)
    {
        const float iy = lufsToY (snapshot.integratedLufs);
        g.setColour (tokens.meterTarget.withAlpha (0.85f));
        g.drawHorizontalLine (static_cast<int> (iy), graphRect.getX() + 1.0f, graphRect.getRight() - 1.0f);
    }
}

void LoudnessPanel::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    const double scale = (wheel.deltaY > 0.0f) ? 0.8 : 1.25;
    visiblePoints = std::clamp (static_cast<int> (std::round (visiblePoints * scale)), 60, static_cast<int> (kMaxHistoryPoints));
    repaint();
}

} // namespace rare::ui
