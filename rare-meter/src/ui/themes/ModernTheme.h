#pragma once

#include "../DesignTokens.h"

namespace rare::ui
{

/**
 * Modern Theme — inspired by FabFilter Pro-Q 3:
 * Ultra-clean charcoal-obsidian graphite surfaces, razor-thin hairlines,
 * warm luminous gold Mix display, crisp ice-cyan Reference comparison,
 * and floating translucent pill controls.
 */
inline DesignTokens makeModernTheme()
{
    DesignTokens t;
    t.id = ThemeId::Modern;
    t.name = "Modern";

    // Pro-Q 3 dark charcoal-obsidian & refined graphite glass
    t.bgCanvas        = juce::Colour (0xff0c0e12);
    t.bgPanel         = juce::Colour (0xff13161c);
    t.bgPanelTop      = juce::Colour (0xff191d25);
    t.bgPanelElevated = juce::Colour (0xff1c212b);
    t.bgMeterWell     = juce::Colour (0xff0a0c10);
    t.border          = juce::Colour (0xff262c38);
    t.borderHighlight = juce::Colour (0x16ffffff);
    t.borderAccent    = juce::Colour (0xfff5b841);
    t.gridLine        = juce::Colour (0xff1c212b);

    t.textPrimary     = juce::Colour (0xfff3f5f8);
    t.textSecondary   = juce::Colour (0xff97a1b3);
    t.textMuted       = juce::Colour (0xff5c6575);

    // Signature Pro-Q 3 Warm Luminous Gold (Mix) vs Ice-Cyan (Reference)
    t.accentPrimary   = juce::Colour (0xfff5b841); // Pro-Q 3 warm amber-gold
    t.accentSecondary = juce::Colour (0xff818cf8); // sleek indigo-violet (Short-Term / Avg)
    t.accentReference = juce::Colour (0xff38bdf8); // crisp ice-cyan (Reference B)
    t.accentPreview   = juce::Colour (0xfff97316); // vibrant studio orange (PREVIEW)
    t.accentSnapshot  = juce::Colour (0xff2dd4bf); // mint-teal (Frozen Snapshot)

    t.meterSafe       = juce::Colour (0xff22c55e); // refined studio emerald
    t.meterTarget     = juce::Colour (0xfff5b841); // warm gold target zone
    t.meterHot        = juce::Colour (0xfff97316); // warm amber-orange
    t.meterClip       = juce::Colour (0xfff43f5e); // crisp rose-red clip

    t.diffPlus        = juce::Colour (0xfff5b841); // gold = mix louder
    t.diffMinus       = juce::Colour (0xff38bdf8); // cyan = mix lighter

    t.cornerRadius            = 10.0f;
    t.borderThickness         = 1.0f;
    t.panelPadding            = 10.0f;
    t.meterSegmentHeight      = 4.0f;
    t.meterSegmentGap         = 1.0f;

    t.pillButtons             = true;
    t.meterSegmented          = false;
    t.steppedCurves           = false;
    t.crtScanlines            = false;
    t.lcdDotMatrix            = false;
    t.crtGlow                 = true;  // subtle luminous Pro-Q 3 curve & readout glow
    t.pixelFontStyle          = false;
    t.drawPixelCornerBrackets = false;

    t.heroReadoutSize  = 44.0f;
    t.metricValueSize  = 17.5f;
    t.sectionTitleSize = 11.5f;
    t.bodySize         = 11.5f;
    t.captionSize      = 10.0f;

    return t;
}

} // namespace rare::ui
