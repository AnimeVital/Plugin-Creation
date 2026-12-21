#pragma once

#include "RareUpdateChecker.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <cmath>
#include <functional>

namespace rare::ui
{

enum class ThemeId : int
{
    Modern   = 0,
    EightBit = 1
};

enum class ShellStyle : int
{
    MatteBlack  = 0,
    StudioCream = 1
};

struct BrandPalette
{
    static inline const juce::Colour bg           { 0xFF080808 };
    static inline const juce::Colour matteBlack   { 0xFF141210 };
    static inline const juce::Colour studioCream  { 0xFFEADFC2 };
    static inline const juce::Colour oledBg       { 0xFF090807 };
    static inline const juce::Colour ink          { 0xFF15110E };
    static inline const juce::Colour cream        { 0xFFEADFC2 };
    static inline const juce::Colour yellow       { 0xFFF5C518 };
    static inline const juce::Colour purple       { 0xFF7B3FC4 };
    static inline const juce::Colour muted        { 0xFF9A9080 };
    static inline const juce::Colour border       { 0xFF2B2420 };

    // Per-plugin signature accent colors (RM-01 through RM-09)
    static inline const juce::Colour accentMeter  { 0xFF38BDF8 }; // RM-01 Cyan
    static inline const juce::Colour accentVinyl  { 0xFFFF6B35 }; // RM-02 Orange
    static inline const juce::Colour accentTape   { 0xFFF5C518 }; // RM-03 Rare Yellow
    static inline const juce::Colour accentCrunch { 0xFFA3E635 }; // RM-04 Acid Lime
    static inline const juce::Colour accentStop   { 0xFFFF3B30 }; // RM-05 Arcade Red
    static inline const juce::Colour accentDuck   { 0xFF3EE68A }; // RM-06 Neon Mint
    static inline const juce::Colour accentDrive  { 0xFFFF8C24 }; // RM-07 Hot Amber
    static inline const juce::Colour accentEq     { 0xFFA855F7 }; // RM-08 Electric Purple
    static inline const juce::Colour accentWobble { 0xFF2DD4BF }; // RM-09 Teal
};

struct ShellPalette
{
    juce::Colour chassis;
    juce::Colour headerBg;
    juce::Colour panelBg;
    juce::Colour panelBorder;
    juce::Colour textPrimary;
    juce::Colour textMuted;
    juce::Colour knobBody;
    juce::Colour knobRingBg;
    juce::Colour screwFace;
    juce::Colour screwSlot;
    juce::Colour buttonBg;
    juce::Colour buttonText;

    static ShellPalette forShell (ShellStyle s) noexcept
    {
        if (s == ShellStyle::StudioCream)
        {
            return {
                juce::Colour (0xFFEADFC2), // chassis: Studio Cream
                juce::Colour (0xFFDFD2B0), // headerBg
                juce::Colour (0xFFE2D6B6), // panelBg
                juce::Colour (0xFFBBA984), // panelBorder
                juce::Colour (0xFF15110E), // textPrimary
                juce::Colour (0xFF5A4E3E), // textMuted
                juce::Colour (0xFF231F1B), // knobBody (dark tactile cap on cream)
                juce::Colour (0xFFC8B994), // knobRingBg
                juce::Colour (0xFFB7A885), // screwFace
                juce::Colour (0xFF5A4E3E), // screwSlot
                juce::Colour (0xFFD6C8A4), // buttonBg
                juce::Colour (0xFF15110E)  // buttonText
            };
        }
        return {
            juce::Colour (0xFF141210), // chassis: Matte-Black
            juce::Colour (0xFF1B1815), // headerBg
            juce::Colour (0xFF1A1714), // panelBg
            juce::Colour (0xFF2E2823), // panelBorder
            juce::Colour (0xFFEADFC2), // textPrimary
            juce::Colour (0xFF9A9080), // textMuted
            juce::Colour (0xFF221E1A), // knobBody
            juce::Colour (0xFF2E2823), // knobRingBg
            juce::Colour (0xFF2C2621), // screwFace
            juce::Colour (0xFF0C0A09), // screwSlot
            juce::Colour (0xFF211D19), // buttonBg
            juce::Colour (0xFFEADFC2)  // buttonText
        };
    }
};

/**
 * Pure-vector JUCE Graphics helpers for The Rare Rack hardware design system.
 * 100% vector, HiDPI/4K crisp, zero bitmap dependencies.
 */
namespace RackGraphics
{

inline void drawHexScrew (juce::Graphics& g, float cx, float cy, float r, const ShellPalette& sp)
{
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (cx - r, cy - r + 1.0f, r * 2.0f, r * 2.0f);

    g.setColour (sp.screwFace);
    g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.drawEllipse (cx - r + 0.5f, cy - r + 0.5f, r * 2.0f - 1.0f, r * 2.0f - 1.0f, 0.8f);

    // Inner hex socket
    juce::Path hex;
    const float hr = r * 0.52f;
    for (int i = 0; i < 6; ++i)
    {
        const float a = static_cast<float> (i) * juce::MathConstants<float>::pi / 3.0f;
        const float px = cx + std::cos (a) * hr;
        const float py = cy + std::sin (a) * hr;
        if (i == 0) hex.startNewSubPath (px, py);
        else hex.lineTo (px, py);
    }
    hex.closeSubPath();
    g.setColour (sp.screwSlot);
    g.fillPath (hex);
}

/**
 * Embedded pure-vector "06 Arcade Hand" Rare Music emblem (crisp geometric pixel-arcade hand).
 */
inline void drawArcadeHandMark (juce::Graphics& g, juce::Rectangle<float> bounds,
                                juce::Colour handColour, juce::Colour accentColour)
{
    const float s = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 12.0f;
    const float ox = bounds.getCentreX() - 6.0f * s;
    const float oy = bounds.getCentreY() - 6.0f * s;

    auto px = [&] (int gx, int gy, int gw, int gh, juce::Colour c) {
        g.setColour (c);
        g.fillRect (ox + gx * s, oy + gy * s, gw * s, gh * s);
    };

    // Arcade rock/pointing pixel hand silhouette (12x12 grid)
    px (2, 1, 2, 5, handColour); // index finger
    px (8, 1, 2, 5, handColour); // pinky finger
    px (4, 4, 4, 2, handColour); // folded middle/ring knuckles
    px (1, 5, 2, 3, handColour); // thumb
    px (2, 6, 8, 4, handColour); // palm
    px (3, 10, 6, 2, accentColour); // wristband in signature accent
    px (4, 7, 4, 1, accentColour);  // arcade pixel highlight
}

inline void drawRackChassis (juce::Graphics& g, juce::Rectangle<int> bounds,
                             ShellStyle shell, juce::Colour accent)
{
    const auto sp = ShellPalette::forShell (shell);
    g.fillAll (sp.chassis);

    auto bf = bounds.toFloat();
    // Subtle outer machined rim
    g.setColour (sp.panelBorder);
    g.drawRect (bf.reduced (0.5f), 1.5f);

    // Subtle top accent pinstripe
    g.setColour (accent.withAlpha (0.85f));
    g.fillRect (0.0f, 0.0f, bf.getWidth(), 2.5f);

    // 4 Corner hex screws
    const float m = 11.0f;
    const float sr = 4.6f;
    drawHexScrew (g, m, m + 2.0f, sr, sp);
    drawHexScrew (g, bf.getRight() - m, m + 2.0f, sr, sp);
    drawHexScrew (g, m, bf.getBottom() - m, sr, sp);
    drawHexScrew (g, bf.getRight() - m, bf.getBottom() - m, sr, sp);
}

inline void drawOledBezel (juce::Graphics& g, juce::Rectangle<int> bounds,
                           juce::Colour accent, bool scanlines = true)
{
    auto bf = bounds.toFloat();
    // Outer recessed bevel
    g.setColour (juce::Colour (0xFF030303));
    g.fillRoundedRectangle (bf, 7.0f);
    g.setColour (accent.withAlpha (0.35f));
    g.drawRoundedRectangle (bf.reduced (0.5f), 7.0f, 1.2f);

    auto inner = bf.reduced (3.0f);
    g.setColour (BrandPalette::oledBg);
    g.fillRoundedRectangle (inner, 5.0f);

    if (scanlines)
    {
        g.saveState();
        g.reduceClipRegion (inner.toNearestInt());
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        for (float y = inner.getY(); y < inner.getBottom(); y += 3.0f)
            g.fillRect (inner.getX(), y, inner.getWidth(), 1.0f);
        g.restoreState();
    }
}

/**
 * Lightweight 2D pixel sprite helper for reactive OLED characters/icons.
 * Each character in `rows[r][c]` maps via `colorLookup(ch)`.
 */
template <typename ColorFn>
inline void drawPixelSprite (juce::Graphics& g, float originX, float originY, float pixelSize,
                             const char* const* rows, int numRows, int numCols, ColorFn&& colorLookup)
{
    for (int r = 0; r < numRows; ++r)
    {
        const char* row = rows[r];
        for (int c = 0; c < numCols && row[c] != '\0'; ++c)
        {
            if (row[c] == '.' || row[c] == ' ')
                continue;
            const juce::Colour col = colorLookup (row[c]);
            if (! col.isTransparent())
            {
                g.setColour (col);
                g.fillRect (originX + c * pixelSize, originY + r * pixelSize, pixelSize, pixelSize);
            }
        }
    }
}

} // namespace RackGraphics

/**
 * Shows the native DAW automation context menu (VST3 IContextMenu / CLAP / AU host menu)
 * via JUCE 8's AudioProcessorEditor::HostContext::getContextMenuForParameter(param).
 */
inline void showParameterContextMenu (juce::Component* target,
                                      juce::AudioProcessorEditor* editor,
                                      juce::RangedAudioParameter* param)
{
    if (param == nullptr || target == nullptr)
        return;

    if (editor != nullptr)
    {
        if (auto* hostCtx = editor->getHostContext())
        {
            if (auto menu = hostCtx->getContextMenuForParameter (param))
            {
                menu->showNativeMenu (target->getScreenBounds().getCentre());
                return;
            }
        }
    }

    juce::PopupMenu fallback;
    fallback.addSectionHeader (param->getName (64));
    fallback.addItem (1, "Reset to Default");
    fallback.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target),
                            [param] (int result) {
                                if (result == 1)
                                {
                                    param->beginChangeGesture();
                                    param->setValueNotifyingHost (param->getDefaultValue());
                                    param->endChangeGesture();
                                }
                            });
}

class RareLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void setTheme (ThemeId t) noexcept { theme = t; }
    ThemeId getTheme() const noexcept { return theme; }
    bool isEightBit() const noexcept { return theme == ThemeId::EightBit; }

    void setShell (ShellStyle s) noexcept { shell = s; }
    ShellStyle getShell() const noexcept { return shell; }
    ShellPalette palette() const noexcept { return ShellPalette::forShell (shell); }

    void setAccent (juce::Colour c) noexcept { signatureAccent = c; }
    juce::Colour getAccent() const noexcept { return signatureAccent; }

    juce::Font makeFont (float height, bool bold = false) const
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(),
                                              height,
                                              bold ? juce::Font::bold : juce::Font::plain));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const auto sp = palette();
        auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                              static_cast<float> (width), static_cast<float> (height)).reduced (4.0f);
        auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        auto cx = bounds.getCentreX();
        auto cy = bounds.getCentreY();
        auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
        if (accent.isTransparent())
            accent = signatureAccent;

        // Track arc
        juce::Path bgArc;
        bgArc.addCentredArc (cx, cy, radius - 1.5f, radius - 1.5f, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (sp.knobRingBg);
        g.strokePath (bgArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Active colored arc ring
        juce::Path valArc;
        valArc.addCentredArc (cx, cy, radius - 1.5f, radius - 1.5f, 0.0f, rotaryStartAngle, angle, true);
        g.setColour (accent);
        g.strokePath (valArc, juce::PathStrokeType (3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Tactile hardware knob cap with subtle depth shadow
        const float capR = std::max (6.0f, radius - 6.5f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (cx - capR, cy - capR + 1.5f, capR * 2.0f, capR * 2.0f);

        juce::ColourGradient grad (sp.knobBody.brighter (0.14f), cx, cy - capR,
                                   sp.knobBody.darker (0.2f), cx, cy + capR, false);
        g.setGradientFill (grad);
        g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawEllipse (cx - capR + 0.5f, cy - capR + 0.5f, capR * 2.0f - 1.0f, capR * 2.0f - 1.0f, 1.0f);

        // Pointer notch
        const float px1 = cx + std::cos (angle - juce::MathConstants<float>::halfPi) * (capR * 0.25f);
        const float py1 = cy + std::sin (angle - juce::MathConstants<float>::halfPi) * (capR * 0.25f);
        const float px2 = cx + std::cos (angle - juce::MathConstants<float>::halfPi) * (capR * 0.82f);
        const float py2 = cy + std::sin (angle - juce::MathConstants<float>::halfPi) * (capR * 0.82f);
        g.setColour (accent);
        g.drawLine (px1, py1, px2, py2, 2.4f);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        juce::ignoreUnused (minSliderPos, maxSliderPos);
        const auto sp = palette();
        auto accent = slider.findColour (juce::Slider::trackColourId);
        if (accent.isTransparent())
            accent = signatureAccent;

        if (style == juce::Slider::LinearVertical)
        {
            const float trackW = 6.0f;
            const float trackX = x + (width - trackW) * 0.5f;
            g.setColour (BrandPalette::oledBg);
            g.fillRoundedRectangle (trackX, static_cast<float> (y), trackW, static_cast<float> (height), 3.0f);
            g.setColour (accent);
            g.fillRoundedRectangle (trackX, sliderPos, trackW, static_cast<float> (y + height) - sliderPos, 3.0f);

            const float thumbH = 14.0f;
            const float thumbW = juce::jmin (static_cast<float> (width) - 6.0f, 26.0f);
            auto thumb = juce::Rectangle<float> (x + (width - thumbW) * 0.5f, sliderPos - thumbH * 0.5f, thumbW, thumbH);
            g.setColour (sp.knobBody);
            g.fillRoundedRectangle (thumb, 3.0f);
            g.setColour (accent);
            g.drawHorizontalLine (static_cast<int> (thumb.getCentreY()), thumb.getX() + 3.0f, thumb.getRight() - 3.0f);
        }
        else
        {
            const float trackH = 6.0f;
            const float trackY = y + (height - trackH) * 0.5f;
            g.setColour (BrandPalette::oledBg);
            g.fillRoundedRectangle (static_cast<float> (x), trackY, static_cast<float> (width), trackH, 3.0f);
            g.setColour (accent);
            g.fillRoundedRectangle (static_cast<float> (x), trackY, sliderPos - static_cast<float> (x), trackH, 3.0f);
            g.setColour (sp.textPrimary);
            g.fillRoundedRectangle (sliderPos - 4.0f, trackY - 3.0f, 8.0f, trackH + 6.0f, 2.0f);
        }
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& bgCol, bool isHighlighted, bool isDown) override
    {
        const auto sp = palette();
        auto b = button.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = button.getToggleState();

        juce::Colour fill = bgCol;
        if (button.isColourSpecified (juce::TextButton::buttonColourId))
        {
            fill = on && button.isColourSpecified (juce::TextButton::buttonOnColourId)
                       ? button.findColour (juce::TextButton::buttonOnColourId)
                       : button.findColour (juce::TextButton::buttonColourId);
        }
        else
        {
            fill = on ? signatureAccent : sp.buttonBg;
        }

        if (isDown) fill = fill.darker (0.18f);
        else if (isHighlighted) fill = fill.brighter (0.1f);

        g.setColour (fill);
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (on ? fill.brighter (0.2f) : sp.panelBorder);
        g.drawRoundedRectangle (b, 5.0f, 1.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool) override
    {
        const auto sp = palette();
        g.setFont (makeFont (11.5f, true));
        juce::Colour tc;
        if (button.isColourSpecified (juce::TextButton::textColourOffId))
            tc = button.getToggleState() && button.isColourSpecified (juce::TextButton::textColourOnId)
                     ? button.findColour (juce::TextButton::textColourOnId)
                     : button.findColour (juce::TextButton::textColourOffId);
        else
            tc = button.getToggleState() ? BrandPalette::bg : sp.buttonText;

        g.setColour (tc);
        g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (4, 2),
                          juce::Justification::centred, 1);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto sp = palette();
        auto b = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height)).reduced (1.0f);
        g.setColour (sp.buttonBg);
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (sp.panelBorder);
        g.drawRoundedRectangle (b, 5.0f, 1.0f);

        box.setColour (juce::ComboBox::textColourId, sp.textPrimary);
        box.setColour (juce::ComboBox::arrowColourId, signatureAccent);

        // Down arrow
        const float ax = width - 14.0f;
        const float ay = height * 0.5f - 2.0f;
        juce::Path p;
        p.addTriangle (ax, ay, ax + 7.0f, ay, ax + 3.5f, ay + 5.0f);
        g.setColour (signatureAccent);
        g.fillPath (p);
    }

private:
    ThemeId theme = ThemeId::Modern;
    ShellStyle shell = ShellStyle::MatteBlack;
    juce::Colour signatureAccent { BrandPalette::yellow };
};

/**
 * Unified top header strip for all Rare Rack plugins (RM-01 to RM-09):
 * - Embedded "06 Arcade Hand" vector mark
 * - Catalog badge (RM-01..RM-09) + condensed uppercase plugin title
 * - Version pill (e.g. v0.3.0)
 * - SHELL pill (Matte-Black / Studio Cream, persisted via juce::PropertiesFile)
 * - Tools Purple UPD pill + clickable Rare Yellow ↑ UPDATE vX.Y pill
 * - LED ACTIVE/BYPASS switch
 */
class RackHeaderBar : public juce::Component
{
public:
    RackHeaderBar (juce::String catalogIdIn,
                   juce::String pluginTitleIn,
                   juce::String updatePluginIdIn,
                   juce::String versionStrIn,
                   juce::Colour accentIn)
        : catalogId (std::move (catalogIdIn)),
          pluginTitle (std::move (pluginTitleIn)),
          versionStr (std::move (versionStrIn)),
          accent (accentIn),
          updateControl (std::move (updatePluginIdIn), versionStr)
    {
        shell = UpdatePreferences::isCreamShell() ? ShellStyle::StudioCream : ShellStyle::MatteBlack;

        shellBtn.setButtonText (shell == ShellStyle::StudioCream ? "SHELL: CREAM" : "SHELL: BLACK");
        shellBtn.setTooltip ("Switch faceplate between Matte-Black and Studio Cream");
        shellBtn.onClick = [this] {
            shell = (shell == ShellStyle::MatteBlack) ? ShellStyle::StudioCream : ShellStyle::MatteBlack;
            UpdatePreferences::setCreamShell (shell == ShellStyle::StudioCream);
            shellBtn.setButtonText (shell == ShellStyle::StudioCream ? "SHELL: CREAM" : "SHELL: BLACK");
            if (onShellChanged)
                onShellChanged (shell);
            repaint();
        };
        addAndMakeVisible (shellBtn);

        bypassBtn.setClickingTogglesState (true);
        bypassBtn.setToggleState (true, juce::dontSendNotification); // true = ACTIVE
        bypassBtn.setButtonText ("ACTIVE");
        bypassBtn.setTooltip ("Toggle plugin active / bypass");
        bypassBtn.onClick = [this] {
            const bool active = bypassBtn.getToggleState();
            bypassBtn.setButtonText (active ? "ACTIVE" : "BYPASS");
            if (onActiveChanged)
                onActiveChanged (active);
            repaint();
        };
        addAndMakeVisible (bypassBtn);

        addAndMakeVisible (updateControl);
    }

    ShellStyle getShell() const noexcept { return shell; }
    bool isActive() const noexcept { return bypassBtn.getToggleState(); }

    std::function<void (ShellStyle)> onShellChanged;
    std::function<void (bool)> onActiveChanged;

    void paint (juce::Graphics& g) override
    {
        const auto sp = ShellPalette::forShell (shell);
        auto b = getLocalBounds();
        g.setColour (sp.headerBg);
        g.fillRect (b);
        g.setColour (sp.panelBorder);
        g.drawHorizontalLine (b.getBottom() - 1, 0.0f, static_cast<float> (b.getWidth()));

        int x = 22; // leave clearance for top-left hex screw
        const int cy = b.getCentreY();

        // Embedded 06 Arcade Hand vector mark
        RackGraphics::drawArcadeHandMark (g, juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (cy - 11), 22.0f, 22.0f),
                                          sp.textPrimary, accent);
        x += 28;

        // Catalog badge (RM-01 .. RM-09)
        auto badge = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (cy - 10), 46.0f, 20.0f);
        g.setColour (accent);
        g.fillRoundedRectangle (badge, 4.0f);
        g.setColour (BrandPalette::bg);
        g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::bold)));
        g.drawText (catalogId, badge.toNearestInt(), juce::Justification::centred);
        x += 54;

        // Condensed uppercase plugin title
        g.setColour (sp.textPrimary);
        g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 15.0f, juce::Font::bold)));
        const int titleW = std::min (150, std::max (80, getWidth() - 480));
        g.drawFittedText (pluginTitle.toUpperCase(), x, cy - 11, titleW, 22, juce::Justification::centredLeft, 1);
        x += titleW + 6;

        // Version pill
        auto verPill = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (cy - 9), 50.0f, 18.0f);
        g.setColour (sp.buttonBg);
        g.fillRoundedRectangle (verPill, 4.0f);
        g.setColour (sp.panelBorder);
        g.drawRoundedRectangle (verPill, 4.0f, 1.0f);
        g.setColour (sp.textMuted);
        g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 10.0f, juce::Font::bold)));
        g.drawText ("v" + versionStr, verPill.toNearestInt(), juce::Justification::centred);

        // LED indicator dot next to ACTIVE/BYPASS switch
        const bool active = bypassBtn.getToggleState();
        const float ledX = static_cast<float> (bypassBtn.getX() - 12);
        const float ledY = static_cast<float> (cy);
        g.setColour (active ? accent : juce::Colour (0xFF4A423C));
        g.fillEllipse (ledX - 4.0f, ledY - 4.0f, 8.0f, 8.0f);
        if (active)
        {
            g.setColour (accent.withAlpha (0.35f));
            g.fillEllipse (ledX - 7.0f, ledY - 7.0f, 14.0f, 14.0f);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (22, 10);
        bypassBtn.setBounds (r.removeFromRight (64));
        r.removeFromRight (18); // LED dot clearance
        updateControl.setBounds (r.removeFromRight (158));
        r.removeFromRight (6);
        shellBtn.setBounds (r.removeFromRight (96));
    }

private:
    juce::String catalogId;
    juce::String pluginTitle;
    juce::String versionStr;
    juce::Colour accent;
    ShellStyle shell = ShellStyle::MatteBlack;
    juce::TextButton shellBtn;
    juce::TextButton bypassBtn;
    UpdateControl updateControl;
};

/**
 * Slider with built-in right-click DAW automation context menu.
 */
class AutomatableSlider : public juce::Slider
{
public:
    AutomatableSlider (juce::AudioProcessorEditor* ed, juce::RangedAudioParameter* p)
        : editor (ed), param (p) {}

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showParameterContextMenu (this, editor, param);
            return;
        }
        juce::Slider::mouseDown (e);
    }

private:
    juce::AudioProcessorEditor* editor = nullptr;
    juce::RangedAudioParameter* param = nullptr;
};

/**
 * TextButton with built-in right-click DAW automation context menu.
 */
class AutomatableButton : public juce::TextButton
{
public:
    AutomatableButton (const juce::String& name, juce::AudioProcessorEditor* ed, juce::RangedAudioParameter* p)
        : juce::TextButton (name), editor (ed), param (p) {}

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showParameterContextMenu (this, editor, param);
            return;
        }
        juce::TextButton::mouseDown (e);
    }

private:
    juce::AudioProcessorEditor* editor = nullptr;
    juce::RangedAudioParameter* param = nullptr;
};

/**
 * Labeled rotary knob wired to APVTS + right-click DAW automation,
 * automatically adapting text colors to Matte-Black / Studio Cream shells.
 */
class LabeledKnob : public juce::Component
{
public:
    LabeledKnob (juce::AudioProcessorValueTreeState& apvts,
                 const juce::String& paramId,
                 const juce::String& displayName,
                 juce::AudioProcessorEditor* editor,
                 juce::Colour accentColour = BrandPalette::yellow)
        : slider (editor, apvts.getParameter (paramId))
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
        slider.setColour (juce::Slider::rotarySliderFillColourId, accentColour);
        slider.setColour (juce::Slider::textBoxTextColourId, BrandPalette::cream);
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (slider);

        label.setText (displayName, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 10.5f, juce::Font::bold)));
        label.setColour (juce::Label::textColourId, BrandPalette::cream);
        addAndMakeVisible (label);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
    }

    // Backward-compatible overload
    LabeledKnob (juce::AudioProcessorValueTreeState& apvts,
                 const juce::String& paramId,
                 const juce::String& displayName,
                 juce::AudioProcessorEditor* editor,
                 bool purpleAccent)
        : LabeledKnob (apvts, paramId, displayName, editor,
                       purpleAccent ? BrandPalette::purple : BrandPalette::yellow) {}

    void applyShell (ShellStyle shell)
    {
        const auto sp = ShellPalette::forShell (shell);
        label.setColour (juce::Label::textColourId, sp.textPrimary);
        slider.setColour (juce::Slider::textBoxTextColourId, sp.textMuted);
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (16));
        slider.setBounds (r);
    }

    AutomatableSlider& getSlider() noexcept { return slider; }

private:
    AutomatableSlider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace rare::ui
