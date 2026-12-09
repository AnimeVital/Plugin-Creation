#pragma once

#include "RareMeterAssets.h"
#include <juce_graphics/juce_graphics.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace rare::ui
{

enum class ThemeId : int
{
    Modern   = 0,
    EightBit = 1
};

enum class EightBitPalette : int
{
    ArcadeCrt = 0,
    GameBoy   = 1,
    Famicom   = 2,
    AmberVfd  = 3
};

enum class LayoutPreset : int
{
    Full      = 0,
    Loudness  = 1,
    Stereo    = 2,
    Spectrum  = 3,
    Reference = 4
};

/**
 * Process-wide embedded OFL typeface cache (loaded once from RareMeterAssets binary data).
 */
struct RareTypefaces
{
    juce::Typeface::Ptr chakraMedium;
    juce::Typeface::Ptr chakraBold;
    juce::Typeface::Ptr plexMonoMedium;
    juce::Typeface::Ptr plexMonoBold;
    juce::Typeface::Ptr silkRegular;
    juce::Typeface::Ptr silkBold;
    juce::Typeface::Ptr pressStart;

    static const RareTypefaces& get()
    {
        static const RareTypefaces instance;
        return instance;
    }

private:
    RareTypefaces()
        : chakraMedium (juce::Typeface::createSystemTypefaceFor (RareMeterAssets::ChakraPetchMedium_ttf, RareMeterAssets::ChakraPetchMedium_ttfSize)),
          chakraBold (juce::Typeface::createSystemTypefaceFor (RareMeterAssets::ChakraPetchBold_ttf, RareMeterAssets::ChakraPetchBold_ttfSize)),
          plexMonoMedium (juce::Typeface::createSystemTypefaceFor (RareMeterAssets::IBMPlexMonoMedium_ttf, RareMeterAssets::IBMPlexMonoMedium_ttfSize)),
          plexMonoBold (juce::Typeface::createSystemTypefaceFor (RareMeterAssets::IBMPlexMonoBold_ttf, RareMeterAssets::IBMPlexMonoBold_ttfSize)),
          silkRegular (juce::Typeface::createSystemTypefaceFor (RareMeterAssets::SilkscreenRegular_ttf, RareMeterAssets::SilkscreenRegular_ttfSize)),
          silkBold (juce::Typeface::createSystemTypefaceFor (RareMeterAssets::SilkscreenBold_ttf, RareMeterAssets::SilkscreenBold_ttfSize)),
          pressStart (juce::Typeface::createSystemTypefaceFor (RareMeterAssets::PressStart2PRegular_ttf, RareMeterAssets::PressStart2PRegular_ttfSize))
    {
    }
};

/**
 * Single source of truth for both Modern (Pro-Q 3 inspired) and 8-bit retro themes (SPEC section 8).
 * Every panel, meter, curve, and control reads exclusively from DesignTokens.
 */
struct DesignTokens
{
    ThemeId id = ThemeId::Modern;
    EightBitPalette palette = EightBitPalette::ArcadeCrt;
    const char* name = "Modern";

    // Surfaces & borders
    juce::Colour bgCanvas;
    juce::Colour bgPanel;
    juce::Colour bgPanelTop;
    juce::Colour bgPanelElevated;
    juce::Colour bgMeterWell;
    juce::Colour border;
    juce::Colour borderHighlight;
    juce::Colour borderAccent;
    juce::Colour gridLine;

    // Typography colors
    juce::Colour textPrimary;
    juce::Colour textSecondary;
    juce::Colour textMuted;

    // Accents
    juce::Colour accentPrimary;    // Mix curve / active highlight
    juce::Colour accentSecondary;  // Short-term / secondary readout
    juce::Colour accentReference;  // Reference track waveform, spectrum & B button
    juce::Colour accentPreview;    // Streaming platform PREVIEW alert banner
    juce::Colour accentSnapshot;   // Frozen snapshot overlay

    // Meter zones
    juce::Colour meterSafe;
    juce::Colour meterTarget;
    juce::Colour meterHot;
    juce::Colour meterClip;

    // Comparison difference curve
    juce::Colour diffPlus;
    juce::Colour diffMinus;

    // Geometry & visual rendering flags
    float cornerRadius = 10.0f;
    float borderThickness = 1.0f;
    float panelPadding = 10.0f;
    float meterSegmentHeight = 5.0f;
    float meterSegmentGap = 2.0f;

    bool pillButtons = true;
    bool meterSegmented = false;
    bool steppedCurves = false;
    bool crtScanlines = false;
    bool lcdDotMatrix = false;
    bool crtGlow = false;
    bool pixelFontStyle = false;
    bool drawPixelCornerBrackets = false;

    // Font sizes (readable from 2m away for hero LUFS/True Peak)
    float heroReadoutSize = 44.0f;
    float metricValueSize = 17.5f;
    float sectionTitleSize = 12.0f;
    float bodySize = 12.0f;
    float captionSize = 10.5f;

    juce::Font makeFont (float height, bool bold = false) const
    {
        const auto& tf = RareTypefaces::get();
        if (pixelFontStyle)
            return juce::Font (juce::FontOptions (bold ? tf.silkBold : tf.silkRegular).withHeight (height * 0.92f));
        return juce::Font (juce::FontOptions (bold ? tf.chakraBold : tf.chakraMedium).withHeight (height));
    }

    juce::Font makeBrandFont (float height) const
    {
        const auto& tf = RareTypefaces::get();
        if (pixelFontStyle)
            return juce::Font (juce::FontOptions (tf.pressStart).withHeight (height * 0.78f));
        return juce::Font (juce::FontOptions (tf.chakraBold).withHeight (height));
    }

    juce::Font makeNumericFont (float height, bool bold = true) const
    {
        const auto& tf = RareTypefaces::get();
        if (pixelFontStyle)
            return juce::Font (juce::FontOptions (bold ? tf.silkBold : tf.silkRegular).withHeight (height * 0.94f));
        return juce::Font (juce::FontOptions (bold ? tf.plexMonoBold : tf.plexMonoMedium).withHeight (height));
    }
};

} // namespace rare::ui
