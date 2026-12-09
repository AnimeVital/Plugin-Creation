#pragma once

#include "../DesignTokens.h"

namespace rare::ui
{

inline DesignTokens makeModernTheme()
{
    DesignTokens t;
    t.id = ThemeId::Modern;
    t.name = "Modern";

    // Obsidian Studio Glass + Luminous Phosphor palette
    t.bgCanvas        = juce::Colour (0xff07090e);
    t.bgPanel         = juce::Colour (0xff10151f);
    t.bgPanelTop      = juce::Colour (0xff171f2e);
    t.bgPanelElevated = juce::Colour (0xff182132);
    t.bgMeterWell     = juce::Colour (0xff06080d);
    t.border          = juce::Colour (0xff232f45);
    t.borderHighlight = juce::Colour (0x1affffff);
    t.borderAccent    = juce::Colour (0xff22d3ee);
    t.gridLine        = juce::Colour (0xff192336);

    t.textPrimary     = juce::Colour (0xfff8fafc);
    t.textSecondary   = juce::Colour (0xff94a3b8);
    t.textMuted       = juce::Colour (0xff5b6b84);

    t.accentPrimary   = juce::Colour (0xff22d3ee); // luminous electric cyan (Mix A)
    t.accentSecondary = juce::Colour (0xffa78bfa); // studio violet (Short-Term / Avg)
    t.accentReference = juce::Colour (0xfff43f8e); // vibrant rose-magenta (Reference B)
    t.accentPreview   = juce::Colour (0xfff59e0b); // solar amber (PREVIEW)
    t.accentSnapshot  = juce::Colour (0xff2dd4bf); // mint-teal (Frozen Snapshot)

    t.meterSafe       = juce::Colour (0xff10b981);
    t.meterTarget     = juce::Colour (0xff22d3ee);
    t.meterHot        = juce::Colour (0xfff59e0b);
    t.meterClip       = juce::Colour (0xfff43f5e);

    t.diffPlus        = juce::Colour (0xfffb923c);
    t.diffMinus       = juce::Colour (0xff38bdf8);

    t.cornerRadius            = 10.0f;
    t.borderThickness         = 1.0f;
    t.panelPadding            = 10.0f;
    t.meterSegmentHeight      = 4.0f;
    t.meterSegmentGap         = 1.0f;

    t.meterSegmented          = false;
    t.steppedCurves           = false;
    t.crtScanlines            = false;
    t.crtGlow                 = true;  // subtle studio phosphor glow on curves/hero
    t.pixelFontStyle          = false;
    t.drawPixelCornerBrackets = false;

    t.heroReadoutSize  = 44.0f;
    t.metricValueSize  = 17.5f;
    t.sectionTitleSize = 12.0f;
    t.bodySize         = 11.5f;
    t.captionSize      = 10.0f;

    return t;
}

} // namespace rare::ui
