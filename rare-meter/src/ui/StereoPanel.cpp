#include "StereoPanel.h"
#include "RareLookAndFeel.h"
#include "themes/ModernTheme.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace rare::ui
{

StereoPanel::StereoPanel()
{
    tokens = makeModernTheme();
    scopeRing.resize (kScopeCapacity);

    modeBtn.setClickingTogglesState (true);
    modeBtn.onClick = [this]
    {
        scopeMode = modeBtn.getToggleState() ? ScopeMode::Polar : ScopeMode::Lissajous;
        modeBtn.setButtonText (scopeMode == ScopeMode::Polar ? "Polar" : "Goniometer");
        repaint();
    };
    modeBtn.setButtonText ("Goniometer");
    addAndMakeVisible (modeBtn);
}

void StereoPanel::setTokens (const DesignTokens& newTokens)
{
    tokens = newTokens;
    repaint();
}

void StereoPanel::clearHistory()
{
    std::fill (scopeRing.begin(), scopeRing.end(), rare::dsp::StereoPair {});
    corrHistory.clear();
    repaint();
}

void StereoPanel::updateData (const rare::dsp::StereoSnapshot& snap,
                              const rare::dsp::StereoPair* scopeSamples,
                              size_t numScopeSamples,
                              const std::array<double, 4>* refBandWidth)
{
    snapshot = snap;
    if (refBandWidth != nullptr)
    {
        refWidth = *refBandWidth;
        hasRefWidth = true;
    }
    else
    {
        hasRefWidth = false;
    }

    if (scopeSamples != nullptr && numScopeSamples > 0)
    {
        for (size_t i = 0; i < numScopeSamples; ++i)
        {
            scopeRing[scopeWritePos] = scopeSamples[i];
            scopeWritePos = (scopeWritePos + 1) % kScopeCapacity;
        }
    }

    corrHistory.push_back (snap.signalActive ? snap.correlation : 0.0);
    while (corrHistory.size() > kCorrHistoryMax)
        corrHistory.pop_front();
}

void StereoPanel::resized()
{
    auto top = getLocalBounds().reduced (10, 6).removeFromTop (22);
    modeBtn.setBounds (top.removeFromRight (90));
}

void StereoPanel::paint (juce::Graphics& g)
{
    RareLookAndFeel::drawPanelFrame (g, getLocalBounds().toFloat(), tokens, snapshot.lowEndMonoWarning, tokens.meterClip);

    auto area = getLocalBounds().reduced (10, 6);
    auto header = area.removeFromTop (22);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.sectionTitleSize, true));
    g.drawText ("STEREO FIELD / PHASE", header.withTrimmedRight (96), juce::Justification::centredLeft);

    area.removeFromTop (6);

    // Mono-compatibility warning banner if triggered (< 120 Hz wide or out of phase)
    if (snapshot.lowEndMonoWarning)
    {
        auto warn = area.removeFromTop (22).toFloat();
        g.setColour (tokens.meterClip.withAlpha (0.28f));
        g.fillRect (warn);
        g.setColour (tokens.meterClip);
        g.drawRect (warn, 1.5f);
        g.setFont (tokens.makeFont (tokens.captionSize, true));
        g.drawText ("! MONO WARNING: LOW END (< 120 Hz) WIDE / OUT OF PHASE", warn.toNearestInt(), juce::Justification::centred);
        area.removeFromTop (4);
    }

    // Bottom section: Correlation + History + Balance + 4-Band Stereo Width
    auto bottomSection = area.removeFromBottom (142);
    area.removeFromBottom (6);

    // Top section: Luminous Scope Well + Side Telemetry Readouts (zero dead space!)
    auto scopeWell = area.toFloat();
    RareLookAndFeel::drawInstrumentWell (g, scopeWell, tokens);

    const bool showSideStats = (scopeWell.getWidth() > 290.0f);
    auto scopeArea = scopeWell.reduced (6.0f);
    juce::Rectangle<float> statsCol;
    if (showSideStats)
    {
        statsCol = scopeArea.removeFromRight (std::min (150.0f, scopeArea.getWidth() * 0.36f));
        scopeArea.removeFromRight (6.0f);
    }

    const float cx = scopeArea.getCentreX();
    const float cy = (scopeMode == ScopeMode::Polar) ? (scopeArea.getBottom() - 10.0f) : scopeArea.getCentreY();
    const float radius = (scopeMode == ScopeMode::Polar)
        ? std::min (scopeArea.getWidth() * 0.47f, scopeArea.getHeight() - 18.0f)
        : (std::min (scopeArea.getWidth(), scopeArea.getHeight()) * 0.45f);

    // Ambient radar glow inside scope
    juce::ColourGradient radarBg (tokens.accentPrimary.withAlpha (0.08f), cx, cy,
                                  juce::Colours::transparentBlack, cx + radius, cy + radius, true);
    g.setGradientFill (radarBg);
    g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    // Graticule rings & axes
    g.setColour (tokens.gridLine.brighter (0.15f));
    if (scopeMode == ScopeMode::Lissajous)
    {
        g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.0f);
        g.drawEllipse (cx - radius * 0.66f, cy - radius * 0.66f, radius * 1.32f, radius * 1.32f, 0.8f);
        g.drawEllipse (cx - radius * 0.33f, cy - radius * 0.33f, radius * 0.66f, radius * 0.66f, 0.8f);
        g.drawLine (cx - radius, cy, cx + radius, cy, 1.0f);
        g.drawLine (cx, cy - radius, cx, cy + radius, 1.0f);
        const float d = radius * 0.7071f;
        g.drawLine (cx - d, cy - d, cx + d, cy + d, 1.0f);
        g.drawLine (cx - d, cy + d, cx + d, cy - d, 1.0f);

        g.setColour (tokens.textMuted);
        g.setFont (tokens.makeFont (9.0f, true));
        g.drawText ("M", static_cast<int> (cx) - 8, static_cast<int> (cy - radius) - 11, 16, 11, juce::Justification::centred);
        g.drawText ("L", static_cast<int> (cx - d) - 12, static_cast<int> (cy - d) - 9, 14, 11, juce::Justification::centred);
        g.drawText ("R", static_cast<int> (cx + d), static_cast<int> (cy - d) - 9, 14, 11, juce::Justification::centred);
        g.drawText ("+S", static_cast<int> (cx + radius) + 2, static_cast<int> (cy) - 6, 18, 12, juce::Justification::centredLeft);
        g.drawText ("-S", static_cast<int> (cx - radius) - 20, static_cast<int> (cy) - 6, 18, 12, juce::Justification::centredRight);
    }
    else
    {
        juce::Path arcOuter, arcMid;
        arcOuter.addCentredArc (cx, cy, radius, radius, 0.0f, -std::numbers::pi_v<float> * 0.5f, std::numbers::pi_v<float> * 0.5f, true);
        arcMid.addCentredArc (cx, cy, radius * 0.5f, radius * 0.5f, 0.0f, -std::numbers::pi_v<float> * 0.5f, std::numbers::pi_v<float> * 0.5f, true);
        g.strokePath (arcOuter, juce::PathStrokeType (1.0f));
        g.strokePath (arcMid, juce::PathStrokeType (0.8f));
        g.drawLine (cx, cy, cx, cy - radius, 1.0f);
        g.drawLine (cx - radius, cy, cx + radius, cy, 1.0f);
        const float d = radius * 0.7071f;
        g.drawLine (cx, cy, cx - d, cy - d, 1.0f);
        g.drawLine (cx, cy, cx + d, cy - d, 1.0f);
    }

    // 2-Pass Phosphor Bloom Goniometer Trace!
    const float ptSize = tokens.pixelFontStyle ? 3.0f : 2.0f;
    constexpr float invSqrt2 = 0.7071067811865475f;

    for (size_t i = 0; i < kScopeCapacity; i += 2)
    {
        const size_t idx = (scopeWritePos + i) % kScopeCapacity;
        const float l = scopeRing[idx].left;
        const float r = scopeRing[idx].right;
        const float mag = std::sqrt (l * l + r * r);
        if (mag < 1e-4f)
            continue;

        const float age = static_cast<float> (i) / static_cast<float> (kScopeCapacity);
        const float ageAlpha = 0.14f + 0.80f * age;
        const float side = (r - l) * invSqrt2;
        const float mid  = (l + r) * invSqrt2;

        float px = cx;
        float py = cy;
        if (scopeMode == ScopeMode::Lissajous)
        {
            px = cx + std::clamp (side, -1.0f, 1.0f) * radius;
            py = cy - std::clamp (mid, -1.0f, 1.0f) * radius;
        }
        else
        {
            const float angle = std::atan2 (side, std::abs (mid) + 1e-6f);
            const float rScaled = std::min (1.0f, mag) * radius;
            px = cx + std::sin (angle) * rScaled;
            py = cy - std::cos (angle) * rScaled;
        }

        const bool outOfPhase = (l * r < 0.0f && std::abs (side) > std::abs (mid));
        const auto col = outOfPhase ? tokens.meterClip : tokens.accentPrimary;

        if (tokens.crtGlow && age > 0.5f)
        {
            g.setColour (col.withAlpha (ageAlpha * 0.22f));
            g.fillRect (px - ptSize * 1.4f, py - ptSize * 1.4f, ptSize * 2.8f, ptSize * 2.8f);
        }
        g.setColour (col.withAlpha (ageAlpha));
        g.fillRect (px - ptSize * 0.5f, py - ptSize * 0.5f, ptSize, ptSize);
    }

    // Right-side Stereo Telemetry Stack inside the scope well
    if (showSideStats)
    {
        auto sc = statsCol.toNearestInt();
        const int cardH = std::max (28, (sc.getHeight() - 8) / 3);

        auto drawStatTile = [&] (juce::Rectangle<int> box, const juce::String& lbl, const juce::String& val, juce::Colour col)
        {
            auto bf = box.toFloat();
            g.setColour (tokens.bgPanelElevated.withAlpha (0.75f));
            if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (bf, 4.0f);
            else g.fillRect (bf);
            g.setColour (col.withAlpha (0.65f));
            g.fillRect (bf.getX(), bf.getY() + 3.0f, 2.5f, bf.getHeight() - 6.0f);

            auto in = box.reduced (7, 2);
            g.setColour (tokens.textMuted);
            g.setFont (tokens.makeFont (8.5f, true));
            g.drawText (lbl, in.removeFromTop (11), juce::Justification::centredLeft);

            g.setColour (col);
            g.setFont (tokens.makeNumericFont (13.0f, true));
            g.drawFittedText (val, in, juce::Justification::centredLeft, 1);
        };

        const int overallPct = static_cast<int> (std::round (snapshot.overallWidth * 100.0));
        drawStatTile (sc.removeFromTop (cardH), "OVERALL WIDTH", juce::String (overallPct) + "%", tokens.accentPrimary);
        sc.removeFromTop (4);

        const juce::String phaseLabel = (! snapshot.signalActive) ? "IDLE"
            : (snapshot.correlation < 0.0 ? "OUT OF PHASE" : (snapshot.correlation < 0.35 ? "WIDE PHASE" : "IN PHASE"));
        const juce::Colour phaseCol = (! snapshot.signalActive) ? tokens.textMuted
            : (snapshot.correlation < 0.0 ? tokens.meterClip : (snapshot.correlation < 0.35 ? tokens.meterHot : tokens.meterSafe));
        drawStatTile (sc.removeFromTop (cardH), "PHASE CHECK", phaseLabel, phaseCol);
        sc.removeFromTop (4);

        const juce::String subLabel = snapshot.lowEndMonoWarning ? "WIDE SUB!" : "MONO SAFE";
        drawStatTile (sc, "LOW END <120Hz", subLabel, snapshot.lowEndMonoWarning ? tokens.meterClip : tokens.meterSafe);
    }

    // --- Correlation bar (-1..+1) ---
    auto corrRow = bottomSection.removeFromTop (22);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.captionSize, true));
    g.drawText ("CORR", corrRow.removeFromLeft (38), juce::Justification::centredLeft);
    auto corrValArea = corrRow.removeFromRight (46);
    g.setColour (snapshot.correlation < 0.0 ? tokens.meterClip : tokens.meterSafe);
    g.setFont (tokens.makeNumericFont (tokens.bodySize, true));
    g.drawText (juce::String (snapshot.correlation >= 0.0 ? "+" : "") + juce::String (snapshot.correlation, 2),
                corrValArea, juce::Justification::centredRight);

    auto corrBar = corrRow.reduced (4, 3).toFloat();
    RareLookAndFeel::drawInstrumentWell (g, corrBar, tokens);
    const float midX = corrBar.getCentreX();
    const float cNorm = static_cast<float> (std::clamp (snapshot.correlation, -1.0, 1.0));
    const float targetX = midX + cNorm * (corrBar.getWidth() * 0.5f);
    const auto cCol = snapshot.correlation < 0.0 ? tokens.meterClip : (snapshot.correlation < 0.3 ? tokens.meterHot : tokens.meterSafe);
    g.setColour (cCol);
    g.fillRect (std::min (midX, targetX), corrBar.getY() + 2.0f, std::abs (targetX - midX), corrBar.getHeight() - 4.0f);
    g.setColour (tokens.textPrimary.withAlpha (0.6f));
    g.drawVerticalLine (static_cast<int> (midX), corrBar.getY(), corrBar.getBottom());

    // --- Correlation History Strip (aligned cleanly with correlation bar) ---
    auto histStrip = bottomSection.removeFromTop (14).withTrimmedLeft (42).withTrimmedRight (50).reduced (0, 2).toFloat();
    g.setColour (tokens.bgMeterWell);
    g.fillRect (histStrip);
    g.setColour (tokens.border.withAlpha (0.6f));
    g.drawRect (histStrip, 1.0f);
    if (! corrHistory.empty())
    {
        const float wPer = histStrip.getWidth() / static_cast<float> (kCorrHistoryMax);
        for (size_t i = 0; i < corrHistory.size(); ++i)
        {
            const double c = corrHistory[i];
            const juce::Colour col = (c < 0.0) ? tokens.meterClip : ((c < 0.35) ? tokens.meterHot : tokens.meterSafe);
            g.setColour (col.withAlpha (0.85f));
            g.fillRect (histStrip.getX() + static_cast<float> (i) * wPer, histStrip.getY() + 1.0f,
                        std::max (1.0f, wPer), histStrip.getHeight() - 2.0f);
        }
    }

    bottomSection.removeFromTop (4);

    // --- L/R Balance Bar ---
    auto balRow = bottomSection.removeFromTop (20);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.captionSize, true));
    g.drawText ("BAL", balRow.removeFromLeft (38), juce::Justification::centredLeft);
    auto balVal = balRow.removeFromRight (46);
    g.setColour (tokens.textPrimary);
    g.setFont (tokens.makeNumericFont (tokens.captionSize, true));
    const juce::String balStr = (std::abs (snapshot.balance) < 0.01)
        ? "CENTER"
        : (juce::String (static_cast<int> (std::round (std::abs (snapshot.balance) * 100.0))) + (snapshot.balance < 0.0 ? "%L" : "%R"));
    g.drawText (balStr, balVal, juce::Justification::centredRight);

    auto balBar = balRow.reduced (4, 3).toFloat();
    RareLookAndFeel::drawInstrumentWell (g, balBar, tokens);
    const float bMid = balBar.getCentreX();
    const float bPos = bMid + static_cast<float> (std::clamp (snapshot.balance, -1.0, 1.0)) * (balBar.getWidth() * 0.5f);
    g.setColour (tokens.accentPrimary);
    g.fillRect (std::min (bMid, bPos), balBar.getY() + 2.0f, std::max (3.0f, std::abs (bPos - bMid)), balBar.getHeight() - 4.0f);
    g.setColour (tokens.textMuted);
    g.drawVerticalLine (static_cast<int> (bMid), balBar.getY(), balBar.getBottom());

    bottomSection.removeFromTop (6);

    // --- 4-Band Stereo Width Bars (smooth gradient or segmented 8-bit LEDs + magenta Ref markers) ---
    const char* bandLabels[4] = { "LOW <120", "LM 120-500", "HM 0.5-2.5k", "HI >2.5k" };
    const int rowH = std::max (15, bottomSection.getHeight() / 4);
    for (int b = 0; b < 4; ++b)
    {
        auto row = bottomSection.removeFromTop (rowH);
        const bool warnLow = (b == 0 && snapshot.lowEndMonoWarning);
        g.setColour (warnLow ? tokens.meterClip : tokens.textSecondary);
        g.setFont (tokens.makeFont (tokens.captionSize, warnLow));
        g.drawText (bandLabels[b], row.removeFromLeft (78), juce::Justification::centredLeft);

        auto pctBox = row.removeFromRight (38);
        const int pct = static_cast<int> (std::round (snapshot.bandWidth[static_cast<size_t> (b)] * 100.0));
        g.setColour (tokens.textPrimary);
        g.setFont (tokens.makeNumericFont (tokens.captionSize, true));
        g.drawText (juce::String (pct) + "%", pctBox, juce::Justification::centredRight);

        auto bar = row.reduced (4, 3).toFloat();
        g.setColour (tokens.bgMeterWell);
        g.fillRect (bar);
        g.setColour (tokens.border.withAlpha (0.55f));
        g.drawRect (bar, 1.0f);

        const float wNorm = static_cast<float> (std::clamp (snapshot.bandWidth[static_cast<size_t> (b)], 0.0, 1.0));
        const auto innerBar = bar.reduced (1.5f);

        if (tokens.meterSegmented)
        {
            const int segs = 22;
            const float segW = innerBar.getWidth() / static_cast<float> (segs);
            const int lit = static_cast<int> (std::round (wNorm * static_cast<float> (segs)));
            for (int s = 0; s < lit; ++s)
            {
                g.setColour (warnLow ? tokens.meterClip : tokens.accentPrimary);
                g.fillRect (innerBar.getX() + static_cast<float> (s) * segW, innerBar.getY(),
                            std::max (1.5f, segW - 1.5f), innerBar.getHeight());
            }
        }
        else if (wNorm > 0.005f)
        {
            juce::ColourGradient grad (warnLow ? tokens.meterClip : tokens.accentPrimary, innerBar.getX(), innerBar.getY(),
                                       warnLow ? tokens.meterHot : tokens.accentSecondary, innerBar.getRight(), innerBar.getY(), false);
            g.setGradientFill (grad);
            g.fillRect (innerBar.withWidth (innerBar.getWidth() * wNorm));
        }

        // Reference band width glowing marker tick
        if (hasRefWidth)
        {
            const float refX = innerBar.getX() + static_cast<float> (std::clamp (refWidth[static_cast<size_t> (b)], 0.0, 1.0)) * innerBar.getWidth();
            g.setColour (tokens.accentReference);
            g.fillRect (refX - 1.5f, bar.getY() - 1.0f, 3.0f, bar.getHeight() + 2.0f);
        }
    }
}

} // namespace rare::ui
