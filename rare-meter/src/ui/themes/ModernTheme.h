#pragma once

#include "../DesignTokens.h"

namespace rare::ui
{

inline DesignTokens makeModernTheme()
{
    DesignTokens t;
    t.id = ThemeId::Modern;
    t.name = "Modern";

    // Studio dark flat palette
    t.bgCanvas        = juce::Colour (0xff0b0e13);
    t.bgPanel         = juce::Colour (0xff131822);
    t.bgPanelElevated = juce::Colour (0xff1b2230);
    t.bgMeterWell     = juce::Colour (0xff0a0d12);
    t.border          = juce::Colour (0xff253042);
    t.borderAccent    = juce::Colour (0xff38bdf8);
    t.gridLine        = juce::Colour (0xff1e293b);

    t.textPrimary     = juce::Colour (0xfff1f5f9);
    t.textSecondary   = juce::Colour (0xff94a3b8);
    t.textMuted       = juce::Colour (0xff64748b);

    t.accentPrimary   = juce::Colour (0xff38bdf8); // crisp studio cyan (Mix)
    t.accentSecondary = juce::Colour (0xffa78bfa); // violet (Short-term / Avg)
    t.accentReference = juce::Colour (0xfff472b6); // rose-magenta (Reference B)
    t.accentPreview   = juce::Colour (0xfff59e0b); // amber warning (PREVIEW)
    t.accentSnapshot  = juce::Colour (0xff2dd4bf); // teal (Frozen Snapshot)

    t.meterSafe       = juce::Colour (0xff22c55e);
    t.meterTarget     = juce::Colour (0xff38bdf8);
    t.meterHot        = juce::Colour (0xfff59e0b);
    t.meterClip       = juce::Colour (0xffef4444);

    t.diffPlus        = juce::Colour (0xfffb923c);
    t.diffMinus       = juce::Colour (0xff38bdf8);

    t.cornerRadius       = 8.0f;
    t.borderThickness    = 1.0f;
    t.panelPadding       = 10.0f;
    t.meterSegmentHeight = 4.0f;
    t.meterSegmentGap    = 1.0f;

    t.meterSegmented = false;
    t.steppedCurves  = false;
    t.crtScanlines   = false;
    t.crtGlow        = false;
    t.pixelFontStyle = false;

    t.heroReadoutSize  = 36.0f;
    t.metricValueSize  = 17.5f;
    t.sectionTitleSize = 12.0f;
    t.bodySize         = 12.0f;
    t.captionSize      = 10.5f;

    return t;
}

} // namespace rare::ui
