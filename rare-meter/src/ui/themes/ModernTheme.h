#pragma once

#include "../DesignTokens.h"
#include <ui/RareUpdateChecker.h>

namespace rare::ui
{

inline DesignTokens makeModernTheme()
{
    DesignTokens t;
    t.id = ThemeId::Modern;
    t.name = "Modern";

    const bool cream = UpdatePreferences::isCreamShell();

    // The Rare Rack palette (Matte-Black #141210 default or Studio Cream #EADFC2) with dark #090807 OLED wells
    t.bgCanvas        = cream ? juce::Colour (0xFFEADFC2) : juce::Colour (0xFF141210);
    t.bgPanel         = cream ? juce::Colour (0xFF1A1714) : juce::Colour (0xFF161310);
    t.bgPanelElevated = cream ? juce::Colour (0xFF231F1B) : juce::Colour (0xFF1E1A16);
    t.bgMeterWell     = juce::Colour (0xFF090807);
    t.border          = cream ? juce::Colour (0xFFBBA984) : juce::Colour (0xFF2E2823);
    t.borderAccent    = juce::Colour (0xFF38BDF8);
    t.gridLine        = juce::Colour (0xFF231E1A);

    t.textPrimary     = juce::Colour (0xFFEADFC2);
    t.textSecondary   = juce::Colour (0xFFB5AA98);
    t.textMuted       = juce::Colour (0xFF8A8072);

    t.accentPrimary   = juce::Colour (0xFF38BDF8); // RM-01 signature Cyan
    t.accentSecondary = juce::Colour (0xFFA855F7); // Electric Purple (Short-term / Avg)
    t.accentReference = juce::Colour (0xFFF472B6); // Rose-magenta (Reference B)
    t.accentPreview   = juce::Colour (0xFFF5C518); // Rare Yellow (PREVIEW)
    t.accentSnapshot  = juce::Colour (0xFF2DD4BF); // Teal (Frozen Snapshot)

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
