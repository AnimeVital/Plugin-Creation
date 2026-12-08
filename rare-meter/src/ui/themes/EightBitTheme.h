#pragma once

#include "../DesignTokens.h"

namespace rare::ui
{

inline DesignTokens makeEightBitTheme (bool enableCrtGlow = true)
{
    DesignTokens t;
    t.id = ThemeId::EightBit;
    t.name = "8-Bit";

    // Curated 8-bit chiptune / CRT hardware limited palette (PICO/NES-inspired studio dark)
    t.bgCanvas        = juce::Colour (0xff090a14);
    t.bgPanel         = juce::Colour (0xff121528);
    t.bgPanelElevated = juce::Colour (0xff1d2342);
    t.bgMeterWell     = juce::Colour (0xff06070d);
    t.border          = juce::Colour (0xff3f4d8c);
    t.borderAccent    = juce::Colour (0xff00f5d4);
    t.gridLine        = juce::Colour (0xff20284d);

    t.textPrimary     = juce::Colour (0xfff8f9fa);
    t.textSecondary   = juce::Colour (0xffa2b2ee);
    t.textMuted       = juce::Colour (0xff6774ab);

    t.accentPrimary   = juce::Colour (0xff00f5d4); // phosphor mint-cyan
    t.accentSecondary = juce::Colour (0xfffee440); // arcade yellow
    t.accentReference = juce::Colour (0xffff2e93); // neon 8-bit magenta
    t.accentPreview   = juce::Colour (0xffff9f1c); // retro amber LED
    t.accentSnapshot  = juce::Colour (0xff9b5de5); // chiptune purple

    t.meterSafe       = juce::Colour (0xff00e436); // classic PICO green
    t.meterTarget     = juce::Colour (0xff00f5d4); // phosphor cyan
    t.meterHot        = juce::Colour (0xffffec27); // arcade yellow
    t.meterClip       = juce::Colour (0xffff004d); // classic 8-bit red

    t.diffPlus        = juce::Colour (0xffff6b35);
    t.diffMinus       = juce::Colour (0xff00bbf9);

    t.cornerRadius       = 0.0f; // sharp pixel corners
    t.borderThickness    = 2.0f; // chunky pixel frame
    t.panelPadding       = 8.0f;
    t.meterSegmentHeight = 6.0f; // chunky LED meter blocks
    t.meterSegmentGap    = 2.0f;

    t.meterSegmented = true;
    t.steppedCurves  = true;
    t.crtScanlines   = enableCrtGlow;
    t.crtGlow        = enableCrtGlow;
    t.pixelFontStyle = true;

    t.heroReadoutSize  = 34.0f;
    t.metricValueSize  = 17.0f;
    t.sectionTitleSize = 12.0f;
    t.bodySize         = 11.5f;
    t.captionSize      = 10.0f;

    return t;
}

} // namespace rare::ui
