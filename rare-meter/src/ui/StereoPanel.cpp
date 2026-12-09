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
    modeBtn.setBounds (top.removeFromRight (84));
}

void StereoPanel::paint (juce::Graphics& g)
{
    RareLookAndFeel::drawPanelFrame (g, getLocalBounds().toFloat(), tokens, snapshot.lowEndMonoWarning);

    auto area = getLocalBounds().reduced (10, 6);
    auto header = area.removeFromTop (22);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.sectionTitleSize, true));
    g.drawText ("STEREO FIELD & PHASE", header.withTrimmedRight (90), juce::Justification::centredLeft);

    area.removeFromTop (6);

    // Mono-compatibility warning banner if triggered (< 120 Hz wide or out of phase)
    if (snapshot.lowEndMonoWarning)
    {
        auto warn = area.removeFromTop (22);
        g.setColour (tokens.meterClip.withAlpha (0.28f));
        g.fillRect (warn);
        g.setColour (tokens.meterClip);
        g.drawRect (warn, 1);
        g.setFont (tokens.makeFont (tokens.captionSize, true));
        g.drawText ("! MONO WARNING: LOW END (< 120 Hz) WIDE / OUT OF PHASE", warn, juce::Justification::centred);
        area.removeFromTop (4);
    }

    // Bottom section: 4-Band Stereo Width + Correlation + History + Balance
    auto bottomSection = area.removeFromBottom (138);
    area.removeFromBottom (6);

    // Top section: Goniometer / Polar Vectorscope
    auto scopeRect = area.toFloat();
    g.setColour (tokens.bgMeterWell);
    if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (scopeRect, 6.0f);
    else g.fillRect (scopeRect);
    g.setColour (tokens.border);
    g.drawRect (scopeRect, 1.0f);

    const float cx = scopeRect.getCentreX();
    const float cy = (scopeMode == ScopeMode::Polar) ? (scopeRect.getBottom() - 14.0f) : scopeRect.getCentreY();
    const float radius = (scopeMode == ScopeMode::Polar)
        ? std::min (scopeRect.getWidth() * 0.45f, scopeRect.getHeight() - 24.0f)
        : (std::min (scopeRect.getWidth(), scopeRect.getHeight()) * 0.43f);

    // Reference axes & rings
    g.setColour (tokens.gridLine);
    if (scopeMode == ScopeMode::Lissajous)
    {
        g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.0f);
        g.drawEllipse (cx - radius * 0.5f, cy - radius * 0.5f, radius, radius, 1.0f);
        g.drawLine (cx - radius, cy, cx + radius, cy, 1.0f); // S axis
        g.drawLine (cx, cy - radius, cx, cy + radius, 1.0f); // M axis
        const float d = radius * 0.7071f;
        g.drawLine (cx - d, cy - d, cx + d, cy + d, 1.0f); // R axis
        g.drawLine (cx - d, cy + d, cx + d, cy - d, 1.0f); // L axis

        g.setColour (tokens.textMuted);
        g.setFont (tokens.makeFont (9.5f, true));
        g.drawText ("M", static_cast<int> (cx) - 8, static_cast<int> (cy - radius) - 12, 16, 12, juce::Justification::centred);
        g.drawText ("L", static_cast<int> (cx - d) - 12, static_cast<int> (cy - d) - 10, 14, 12, juce::Justification::centred);
        g.drawText ("R", static_cast<int> (cx + d), static_cast<int> (cy - d) - 10, 14, 12, juce::Justification::centred);
    }
    else
    {
        // Polar semicircle (-90 deg L to +90 deg R, 0 deg M straight up)
        juce::Path arcOuter, arcInner;
        arcOuter.addCentredArc (cx, cy, radius, radius, 0.0f, -std::numbers::pi_v<float> * 0.5f, std::numbers::pi_v<float> * 0.5f, true);
        arcInner.addCentredArc (cx, cy, radius * 0.5f, radius * 0.5f, 0.0f, -std::numbers::pi_v<float> * 0.5f, std::numbers::pi_v<float> * 0.5f, true);
        g.strokePath (arcOuter, juce::PathStrokeType (1.0f));
        g.strokePath (arcInner, juce::PathStrokeType (1.0f));
        g.drawLine (cx, cy, cx, cy - radius, 1.0f);
        g.drawLine (cx - radius, cy, cx + radius, cy, 1.0f);
        const float d = radius * 0.7071f;
        g.drawLine (cx, cy, cx - d, cy - d, 1.0f);
        g.drawLine (cx, cy, cx + d, cy - d, 1.0f);
    }

    // Plot scope phosphor points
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

        const float ageAlpha = 0.15f + 0.75f * (static_cast<float> (i) / static_cast<float> (kScopeCapacity));
        const float side = (r - l) * invSqrt2; // +right, -left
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
        g.setColour ((outOfPhase ? tokens.meterClip : tokens.accentPrimary).withAlpha (ageAlpha));
        g.fillRect (px - ptSize * 0.5f, py - ptSize * 0.5f, ptSize, ptSize);
    }

    // --- Correlation bar (-1..+1) ---
    auto corrRow = bottomSection.removeFromTop (22);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.captionSize, true));
    g.drawText ("CORR", corrRow.removeFromLeft (36), juce::Justification::centredLeft);
    auto corrValArea = corrRow.removeFromRight (44);
    g.setColour (snapshot.correlation < 0.0 ? tokens.meterClip : tokens.meterSafe);
    g.setFont (tokens.makeNumericFont (tokens.bodySize, true));
    g.drawText (juce::String (snapshot.correlation >= 0.0 ? "+" : "") + juce::String (snapshot.correlation, 2),
                corrValArea, juce::Justification::centredRight);

    auto corrBar = corrRow.reduced (4, 4).toFloat();
    g.setColour (tokens.bgMeterWell);
    g.fillRect (corrBar);
    g.setColour (tokens.border);
    g.drawRect (corrBar, 1.0f);
    const float midX = corrBar.getCentreX();
    const float cNorm = static_cast<float> (std::clamp (snapshot.correlation, -1.0, 1.0));
    const float targetX = midX + cNorm * (corrBar.getWidth() * 0.5f);
    g.setColour (snapshot.correlation < 0.0 ? tokens.meterClip : (snapshot.correlation < 0.3 ? tokens.meterHot : tokens.meterSafe));
    g.fillRect (std::min (midX, targetX), corrBar.getY() + 1.0f, std::abs (targetX - midX), corrBar.getHeight() - 2.0f);
    g.setColour (tokens.textMuted);
    g.drawVerticalLine (static_cast<int> (midX), corrBar.getY(), corrBar.getBottom());

    // --- Correlation History Strip ---
    auto histStrip = bottomSection.removeFromTop (14).reduced (40, 2).toFloat();
    g.setColour (tokens.bgMeterWell);
    g.fillRect (histStrip);
    if (! corrHistory.empty())
    {
        const float wPer = histStrip.getWidth() / static_cast<float> (kCorrHistoryMax);
        for (size_t i = 0; i < corrHistory.size(); ++i)
        {
            const double c = corrHistory[i];
            juce::Colour col = (c < 0.0) ? tokens.meterClip : ((c < 0.35) ? tokens.meterHot : tokens.meterSafe);
            g.setColour (col.withAlpha (0.8f));
            g.fillRect (histStrip.getX() + static_cast<float> (i) * wPer, histStrip.getY(), std::max (1.0f, wPer), histStrip.getHeight());
        }
    }

    bottomSection.removeFromTop (4);

    // --- L/R Balance Bar ---
    auto balRow = bottomSection.removeFromTop (20);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.captionSize, true));
    g.drawText ("BAL", balRow.removeFromLeft (36), juce::Justification::centredLeft);
    auto balVal = balRow.removeFromRight (44);
    g.setColour (tokens.textPrimary);
    g.setFont (tokens.makeNumericFont (tokens.captionSize, true));
    const juce::String balStr = (std::abs (snapshot.balance) < 0.01)
        ? "C"
        : (juce::String (static_cast<int> (std::round (std::abs (snapshot.balance) * 100.0))) + (snapshot.balance < 0.0 ? "%L" : "%R"));
    g.drawText (balStr, balVal, juce::Justification::centredRight);

    auto balBar = balRow.reduced (4, 4).toFloat();
    g.setColour (tokens.bgMeterWell);
    g.fillRect (balBar);
    const float bMid = balBar.getCentreX();
    const float bPos = bMid + static_cast<float> (std::clamp (snapshot.balance, -1.0, 1.0)) * (balBar.getWidth() * 0.5f);
    g.setColour (tokens.accentPrimary);
    g.fillRect (std::min (bMid, bPos), balBar.getY() + 1.0f, std::max (2.0f, std::abs (bPos - bMid)), balBar.getHeight() - 2.0f);
    g.setColour (tokens.textMuted);
    g.drawVerticalLine (static_cast<int> (bMid), balBar.getY(), balBar.getBottom());

    bottomSection.removeFromTop (6);

    // --- 4-Band Stereo Width Bars ---
    const char* bandLabels[4] = { "LOW <120", "LM 120-500", "HM 0.5-2.5k", "HI >2.5k" };
    const int rowH = std::max (14, bottomSection.getHeight() / 4);
    for (int b = 0; b < 4; ++b)
    {
        auto row = bottomSection.removeFromTop (rowH);
        g.setColour ((b == 0 && snapshot.lowEndMonoWarning) ? tokens.meterClip : tokens.textSecondary);
        g.setFont (tokens.makeFont (tokens.captionSize, b == 0 && snapshot.lowEndMonoWarning));
        g.drawText (bandLabels[b], row.removeFromLeft (72), juce::Justification::centredLeft);

        auto pctBox = row.removeFromRight (38);
        const int pct = static_cast<int> (std::round (snapshot.bandWidth[static_cast<size_t> (b)] * 100.0));
        g.setColour (tokens.textPrimary);
        g.setFont (tokens.makeNumericFont (tokens.captionSize, true));
        g.drawText (juce::String (pct) + "%", pctBox, juce::Justification::centredRight);

        auto bar = row.reduced (4, 3).toFloat();
        g.setColour (tokens.bgMeterWell);
        g.fillRect (bar);

        const float wNorm = static_cast<float> (std::clamp (snapshot.bandWidth[static_cast<size_t> (b)], 0.0, 1.0));
        const juce::Colour fillCol = (b == 0 && snapshot.lowEndMonoWarning) ? tokens.meterClip : tokens.accentPrimary;
        g.setColour (fillCol);
        g.fillRect (bar.withWidth (bar.getWidth() * wNorm));

        // Side-by-side Reference band width marker tick!
        if (hasRefWidth)
        {
            const float refX = bar.getX() + static_cast<float> (std::clamp (refWidth[static_cast<size_t> (b)], 0.0, 1.0)) * bar.getWidth();
            g.setColour (tokens.accentReference);
            g.fillRect (refX - 1.5f, bar.getY() - 1.0f, 3.0f, bar.getHeight() + 2.0f);
        }
    }
}

} // namespace rare::ui
