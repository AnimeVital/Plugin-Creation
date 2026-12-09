#pragma once

#include "../DesignTokens.h"

namespace rare::ui
{

inline DesignTokens makeEightBitTheme (bool enableCrtGlow = true)
{
    DesignTokens t;
    t.id = ThemeId::EightBit;
    t.name = "8-Bit";

    // Authentic PICO / Japanese Arcade CRT Mastering Deck palette
    t.bgCanvas        = juce::Colour (0xff05060e);
    t.bgPanel         = juce::Colour (0xff0d1024);
    t.bgPanelTop      = juce::Colour (0xff151a38);
    t.bgPanelElevated = juce::Colour (0xff192045);
    t.bgMeterWell     = juce::Colour (0xff04050b);
    t.border          = juce::Colour (0xff374587);
    t.borderHighlight = juce::Colour (0xff586cc7);
    t.borderAccent    = juce::Colour (0xff00f5d4);
    t.gridLine        = juce::Colour (0xff1c244d);

    t.textPrimary     = juce::Colour (0xfffefefe);
    t.textSecondary   = juce::Colour (0xff9aaef2);
    t.textMuted       = juce::Colour (0xff5c6ca8);

    t.accentPrimary   = juce::Colour (0xff00f5d4); // CRT phosphor mint-cyan
    t.accentSecondary = juce::Colour (0xffffe64d); // arcade coin yellow
    t.accentReference = juce::Colour (0xffff2a85); // neon arcade magenta
    t.accentPreview   = juce::Colour (0xffff9f1c); // retro amber LED
    t.accentSnapshot  = juce::Colour (0xffb56bff); // chiptune violet

    t.meterSafe       = juce::Colour (0xff00e436); // classic PICO-8 green
    t.meterTarget     = juce::Colour (0xff00f5d4); // phosphor cyan
    t.meterHot        = juce::Colour (0xffffec27); // arcade yellow
    t.meterClip       = juce::Colour (0xffff004d); // classic 8-bit red

    t.diffPlus        = juce::Colour (0xffff6b35);
    t.diffMinus       = juce::Colour (0xff29adff);

    t.cornerRadius            = 0.0f; // razor-sharp pixel corners
    t.borderThickness         = 2.0f; // chunky pixel hardware bezel
    t.panelPadding            = 8.0f;
    t.meterSegmentHeight      = 5.0f; // chunky LED meter bricks
    t.meterSegmentGap         = 2.0f;

    t.meterSegmented          = true;
    t.steppedCurves           = true;
    t.crtScanlines            = enableCrtGlow;
    t.crtGlow                 = enableCrtGlow;
    t.pixelFontStyle          = true;
    t.drawPixelCornerBrackets = true;

    t.heroReadoutSize  = 40.0f;
    t.metricValueSize  = 16.5f;
    t.sectionTitleSize = 11.5f;
    t.bodySize         = 11.0f;
    t.captionSize      = 9.5f;

    return t;
}

} // namespace rare::ui
