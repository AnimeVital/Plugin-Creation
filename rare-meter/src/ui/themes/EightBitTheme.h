#pragma once

#include "../DesignTokens.h"

namespace rare::ui
{

inline DesignTokens makeEightBitTheme (bool enableCrtGlow = true,
                                       EightBitPalette palette = EightBitPalette::ArcadeCrt)
{
    DesignTokens t;
    t.id = ThemeId::EightBit;
    t.palette = palette;
    t.name = "8-Bit";

    // Common retro hardware geometry
    t.cornerRadius            = 0.0f;
    t.borderThickness         = 2.0f;
    t.panelPadding            = 8.0f;
    t.meterSegmentHeight      = 5.0f;
    t.meterSegmentGap         = 2.0f;
    t.pillButtons             = false;
    t.meterSegmented          = true;
    t.steppedCurves           = true;
    t.crtScanlines            = enableCrtGlow && (palette != EightBitPalette::GameBoy);
    t.lcdDotMatrix            = enableCrtGlow && (palette == EightBitPalette::GameBoy);
    t.crtGlow                 = enableCrtGlow;
    t.pixelFontStyle          = true;
    t.drawPixelCornerBrackets = true;

    t.heroReadoutSize  = 40.0f;
    t.metricValueSize  = 16.5f;
    t.sectionTitleSize = 11.5f;
    t.bodySize         = 11.0f;
    t.captionSize      = 9.5f;

    switch (palette)
    {
        case EightBitPalette::GameBoy:
            // Authentic DMG-01 Olive Dot-Matrix LCD Palette
            t.bgCanvas        = juce::Colour (0xff0b1f0b);
            t.bgPanel         = juce::Colour (0xff122d12);
            t.bgPanelTop      = juce::Colour (0xff193c19);
            t.bgPanelElevated = juce::Colour (0xff204d20);
            t.bgMeterWell     = juce::Colour (0xff081808);
            t.border          = juce::Colour (0xff3c733c);
            t.borderHighlight = juce::Colour (0xff8bac0f);
            t.borderAccent    = juce::Colour (0xff9bbc0f);
            t.gridLine        = juce::Colour (0xff1f471f);

            t.textPrimary     = juce::Colour (0xffd2e685);
            t.textSecondary   = juce::Colour (0xff9bbc0f);
            t.textMuted       = juce::Colour (0xff5c8a3c);

            t.accentPrimary   = juce::Colour (0xff9bbc0f); // classic bright Game Boy green
            t.accentSecondary = juce::Colour (0xffd2e685); // highlight phosphor olive
            t.accentReference = juce::Colour (0xffe6d84d); // warm cartridge yellow-olive
            t.accentPreview   = juce::Colour (0xfff4d03f); // retro amber LCD badge
            t.accentSnapshot  = juce::Colour (0xff76c893);

            t.meterSafe       = juce::Colour (0xff8bac0f);
            t.meterTarget     = juce::Colour (0xff9bbc0f);
            t.meterHot        = juce::Colour (0xffd2e685);
            t.meterClip       = juce::Colour (0xffff595e);

            t.diffPlus        = juce::Colour (0xffe6d84d);
            t.diffMinus       = juce::Colour (0xff76c893);
            break;

        case EightBitPalette::Famicom:
            // Classic NES / Famicom Crimson + Gold + Cream Arcade Cabinet
            t.bgCanvas        = juce::Colour (0xff0c080f);
            t.bgPanel         = juce::Colour (0xff18101c);
            t.bgPanelTop      = juce::Colour (0xff24172b);
            t.bgPanelElevated = juce::Colour (0xff2d1c36);
            t.bgMeterWell     = juce::Colour (0xff09060c);
            t.border          = juce::Colour (0xff6b3048);
            t.borderHighlight = juce::Colour (0xffb84a68);
            t.borderAccent    = juce::Colour (0xffffd700);
            t.gridLine        = juce::Colour (0xff2c1a33);

            t.textPrimary     = juce::Colour (0xfff8f2e2); // warm Famicom cream
            t.textSecondary   = juce::Colour (0xffd8b4a0);
            t.textMuted       = juce::Colour (0xff876678);

            t.accentPrimary   = juce::Colour (0xffffd700); // Famicom cartridge gold
            t.accentSecondary = juce::Colour (0xfff8f2e2); // crisp cream
            t.accentReference = juce::Colour (0xffff2e4c); // iconic Famicom crimson red
            t.accentPreview   = juce::Colour (0xffff7b00); // fiery orange
            t.accentSnapshot  = juce::Colour (0xff38bdf8);

            t.meterSafe       = juce::Colour (0xff38d975);
            t.meterTarget     = juce::Colour (0xffffd700);
            t.meterHot        = juce::Colour (0xffff7b00);
            t.meterClip       = juce::Colour (0xffff1e42);

            t.diffPlus        = juce::Colour (0xffff2e4c);
            t.diffMinus       = juce::Colour (0xffffd700);
            break;

        case EightBitPalette::AmberVfd:
            // Vintage Japanese Studio Rack Vacuum Fluorescent Display (Amber/Orange Phosphor)
            t.bgCanvas        = juce::Colour (0xff060402);
            t.bgPanel         = juce::Colour (0xff120c06);
            t.bgPanelTop      = juce::Colour (0xff1c1309);
            t.bgPanelElevated = juce::Colour (0xff26190c);
            t.bgMeterWell     = juce::Colour (0xff050301);
            t.border          = juce::Colour (0xff6e4314);
            t.borderHighlight = juce::Colour (0xffb36c1e);
            t.borderAccent    = juce::Colour (0xffffae00);
            t.gridLine        = juce::Colour (0xff2b1a09);

            t.textPrimary     = juce::Colour (0xffffdfa0);
            t.textSecondary   = juce::Colour (0xffd99538);
            t.textMuted       = juce::Colour (0xff825420);

            t.accentPrimary   = juce::Colour (0xffffaa00); // glowing VFD amber
            t.accentSecondary = juce::Colour (0xffffdd75); // bright hot filament
            t.accentReference = juce::Colour (0xff00e5ff); // contrast cyan VFD indicator
            t.accentPreview   = juce::Colour (0xffff5e1a); // fiery orange VFD alert
            t.accentSnapshot  = juce::Colour (0xffffdd75);

            t.meterSafe       = juce::Colour (0xffd98200);
            t.meterTarget     = juce::Colour (0xffffaa00);
            t.meterHot        = juce::Colour (0xffff6600);
            t.meterClip       = juce::Colour (0xffff2400);

            t.diffPlus        = juce::Colour (0xffff5e1a);
            t.diffMinus       = juce::Colour (0xff00e5ff);
            break;

        case EightBitPalette::ArcadeCrt:
        default:
            // Neon Arcade CRT / PICO-8 Mastering Deck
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
            break;
    }

    return t;
}

} // namespace rare::ui
