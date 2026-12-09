#include "RareLookAndFeel.h"
#include "themes/ModernTheme.h"

namespace rare::ui
{

RareLookAndFeel::RareLookAndFeel()
{
    setTokens (makeModernTheme());
}

void RareLookAndFeel::setTokens (const DesignTokens& newTokens)
{
    tokens = newTokens;
    setColour (juce::ResizableWindow::backgroundColourId, tokens.bgCanvas);
    setColour (juce::Label::textColourId, tokens.textPrimary);
    setColour (juce::TextButton::buttonColourId, tokens.bgPanelElevated);
    setColour (juce::TextButton::buttonOnColourId, tokens.accentPrimary);
    setColour (juce::TextButton::textColourOffId, tokens.textPrimary);
    setColour (juce::TextButton::textColourOnId, tokens.bgCanvas);
    setColour (juce::ComboBox::backgroundColourId, tokens.bgPanelElevated);
    setColour (juce::ComboBox::textColourId, tokens.textPrimary);
    setColour (juce::ComboBox::outlineColourId, tokens.border);
    setColour (juce::PopupMenu::backgroundColourId, tokens.bgPanelElevated);
    setColour (juce::PopupMenu::textColourId, tokens.textPrimary);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, tokens.accentPrimary);
    setColour (juce::PopupMenu::highlightedTextColourId, tokens.bgCanvas);
    setColour (juce::Slider::trackColourId, tokens.accentPrimary);
    setColour (juce::Slider::backgroundColourId, tokens.bgMeterWell);
    setColour (juce::Slider::thumbColourId, tokens.textPrimary);
}

void RareLookAndFeel::drawPanelFrame (juce::Graphics& g,
                                      juce::Rectangle<float> bounds,
                                      const DesignTokens& t,
                                      bool highlighted,
                                      juce::Colour customAccent)
{
    const auto accent = customAccent.isTransparent() ? t.borderAccent : customAccent;
    const auto border = highlighted ? accent : t.border;

    if (t.cornerRadius > 0.5f)
    {
        juce::ColourGradient grad (t.bgPanelTop, bounds.getX(), bounds.getY(),
                                   t.bgPanel, bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (bounds, t.cornerRadius);

        // Subtle glass specular highlight across the top rim
        g.setColour (t.borderHighlight);
        g.drawHorizontalLine (static_cast<int> (bounds.getY() + 1.0f),
                              bounds.getX() + t.cornerRadius,
                              bounds.getRight() - t.cornerRadius);

        if (highlighted)
        {
            g.setColour (accent.withAlpha (0.14f));
            g.drawRoundedRectangle (bounds.reduced (1.5f), t.cornerRadius, 3.0f);
        }

        g.setColour (border);
        g.drawRoundedRectangle (bounds.reduced (0.5f), t.cornerRadius, t.borderThickness);
    }
    else
    {
        // Authentic retro 8-bit beveled hardware cabinet frame
        juce::ColourGradient grad (t.bgPanelTop, bounds.getX(), bounds.getY(),
                                   t.bgPanel, bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRect (bounds);

        // Outer border + inner top/left bevel highlight
        g.setColour (border);
        g.drawRect (bounds, t.borderThickness);

        g.setColour (t.borderHighlight.withAlpha (0.35f));
        g.fillRect (bounds.getX() + 2.0f, bounds.getY() + 2.0f, bounds.getWidth() - 4.0f, 1.0f);
        g.fillRect (bounds.getX() + 2.0f, bounds.getY() + 2.0f, 1.0f, bounds.getHeight() - 4.0f);

        // Signature 8-bit pixel L-brackets on all 4 corners
        if (t.drawPixelCornerBrackets)
        {
            const float len = 7.0f;
            const float th = 2.0f;
            const auto cornerCol = highlighted ? accent : t.accentPrimary.withAlpha (0.65f);
            g.setColour (cornerCol);
            // Top-left
            g.fillRect (bounds.getX(), bounds.getY(), len, th);
            g.fillRect (bounds.getX(), bounds.getY(), th, len);
            // Top-right
            g.fillRect (bounds.getRight() - len, bounds.getY(), len, th);
            g.fillRect (bounds.getRight() - th, bounds.getY(), th, len);
            // Bottom-left
            g.fillRect (bounds.getX(), bounds.getBottom() - th, len, th);
            g.fillRect (bounds.getX(), bounds.getBottom() - len, th, len);
            // Bottom-right
            g.fillRect (bounds.getRight() - len, bounds.getBottom() - th, len, th);
            g.fillRect (bounds.getRight() - th, bounds.getBottom() - len, th, len);
        }
    }
}

void RareLookAndFeel::drawInstrumentWell (juce::Graphics& g,
                                          juce::Rectangle<float> bounds,
                                          const DesignTokens& t)
{
    g.setColour (t.bgMeterWell);
    if (t.cornerRadius > 0.5f)
    {
        g.fillRoundedRectangle (bounds, 6.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.5f);
        g.setColour (t.border.withAlpha (0.65f));
        g.drawRoundedRectangle (bounds, 6.0f, 1.0f);
    }
    else
    {
        g.fillRect (bounds);
        g.setColour (t.border);
        g.drawRect (bounds, 1.5f);
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillRect (bounds.getX() + 1.5f, bounds.getY() + 1.5f, bounds.getWidth() - 3.0f, 2.0f);
    }
}

void RareLookAndFeel::drawCrtOverlayIfEnabled (juce::Graphics& g,
                                               juce::Rectangle<int> bounds,
                                               const DesignTokens& t)
{
    if (! t.crtScanlines && ! t.lcdDotMatrix)
        return;

    if (t.lcdDotMatrix)
    {
        // Authentic Game Boy DMG-01 fine pixel dot-matrix grid overlay
        g.setColour (juce::Colours::black.withAlpha (0.14f));
        for (int y = bounds.getY(); y < bounds.getBottom(); y += 3)
            g.fillRect (bounds.getX(), y, bounds.getWidth(), 1);
        g.setColour (juce::Colours::black.withAlpha (0.09f));
        for (int x = bounds.getX(); x < bounds.getRight(); x += 3)
            g.fillRect (x, bounds.getY(), 1, bounds.getHeight());
    }
    else if (t.crtScanlines)
    {
        // Crisp horizontal CRT phosphor scanlines
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        for (int y = bounds.getY(); y < bounds.getBottom(); y += 3)
            g.fillRect (bounds.getX(), y, bounds.getWidth(), 1);
    }

    // Subtle CRT/LCD bezel edge vignette
    const auto bf = bounds.toFloat();
    juce::ColourGradient vig (juce::Colours::transparentBlack, bf.getCentreX(), bf.getCentreY(),
                              juce::Colours::black.withAlpha (0.26f), bf.getX(), bf.getY(), true);
    g.setGradientFill (vig);
    g.fillRect (bf);
}

void RareLookAndFeel::drawButtonBackground (juce::Graphics& g,
                                            juce::Button& button,
                                            const juce::Colour& backgroundColour,
                                            bool shouldDrawButtonAsHighlighted,
                                            bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool toggled = button.getToggleState();

    auto baseColour = backgroundColour;
    if (shouldDrawButtonAsDown)
        baseColour = baseColour.brighter (0.18f);
    else if (shouldDrawButtonAsHighlighted)
        baseColour = baseColour.brighter (0.10f);

    if (tokens.cornerRadius > 0.5f)
    {
        // Sleek Pro-Q 3 translucent pill radius in Modern mode
        const float r = tokens.pillButtons ? std::min (bounds.getHeight() * 0.45f, 11.0f) : std::min (6.0f, tokens.cornerRadius);
        if (toggled)
        {
            juce::ColourGradient grad (baseColour.brighter (0.14f), bounds.getX(), bounds.getY(),
                                       baseColour.darker (0.08f), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill (grad);
        }
        else
        {
            juce::ColourGradient grad (baseColour.withAlpha (0.88f), bounds.getX(), bounds.getY(),
                                       baseColour.darker (0.12f).withAlpha (0.92f), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill (grad);
        }
        g.fillRoundedRectangle (bounds, r);
        g.setColour (toggled ? baseColour.brighter (0.40f) : tokens.border);
        g.drawRoundedRectangle (bounds, r, 1.0f);
    }
    else
    {
        g.setColour (baseColour);
        g.fillRect (bounds);
        // Classic 8-bit 3D pixel bevel
        g.setColour (toggled ? juce::Colours::white.withAlpha (0.45f) : tokens.borderHighlight.withAlpha (0.4f));
        g.fillRect (bounds.getX() + 1.0f, bounds.getY() + 1.0f, bounds.getWidth() - 2.0f, 1.5f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRect (bounds.getX() + 1.0f, bounds.getBottom() - 2.0f, bounds.getWidth() - 2.0f, 1.5f);

        g.setColour (toggled ? tokens.textPrimary : tokens.border);
        g.drawRect (bounds, 1.5f);
    }
}

void RareLookAndFeel::drawButtonText (juce::Graphics& g,
                                      juce::TextButton& button,
                                      bool,
                                      bool)
{
    const bool toggled = button.getToggleState();
    auto textCol = button.findColour (toggled ? juce::TextButton::textColourOnId
                                              : juce::TextButton::textColourOffId);
    g.setColour (textCol.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.45f));
    g.setFont (tokens.makeFont (tokens.bodySize, toggled));
    g.drawFittedText (button.getButtonText(),
                      button.getLocalBounds().reduced (4, 1),
                      juce::Justification::centred,
                      1);
}

void RareLookAndFeel::drawComboBox (juce::Graphics& g,
                                    int width, int height, bool,
                                    int, int, int, int,
                                    juce::ComboBox&)
{
    auto bounds = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height)).reduced (0.5f);
    g.setColour (tokens.bgPanelElevated);
    if (tokens.cornerRadius > 0.5f)
    {
        g.fillRoundedRectangle (bounds, 5.0f);
        g.setColour (tokens.border);
        g.drawRoundedRectangle (bounds, 5.0f, 1.0f);
    }
    else
    {
        g.fillRect (bounds);
        g.setColour (tokens.border);
        g.drawRect (bounds, 1.5f);
    }

    // Crisp compact chevron on right
    const float cx = static_cast<float> (width) - 9.0f;
    const float cy = static_cast<float> (height) * 0.5f;
    juce::Path arrow;
    arrow.startNewSubPath (cx - 3.2f, cy - 1.5f);
    arrow.lineTo (cx, cy + 2.2f);
    arrow.lineTo (cx + 3.2f, cy - 1.5f);
    g.setColour (tokens.accentPrimary.withAlpha (0.85f));
    g.strokePath (arrow, juce::PathStrokeType (1.5f));
}

void RareLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    // Compact padding so dropdown text NEVER truncates to "..."
    label.setBounds (4, 1, std::max (8, box.getWidth() - 17), box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

juce::Font RareLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return tokens.makeFont (tokens.captionSize + 0.5f, false);
}

void RareLookAndFeel::drawLinearSlider (juce::Graphics& g,
                                        int x, int y, int width, int height,
                                        float sliderPos, float, float,
                                        juce::Slider::SliderStyle,
                                        juce::Slider&)
{
    const float trackY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
    const float trackH = tokens.pixelFontStyle ? 6.0f : 4.0f;
    auto track = juce::Rectangle<float> (static_cast<float> (x), trackY - trackH * 0.5f, static_cast<float> (width), trackH);

    g.setColour (tokens.bgMeterWell);
    g.fillRect (track);

    auto filled = track.withRight (sliderPos);
    g.setColour (tokens.accentPrimary);
    g.fillRect (filled);

    const float thumbW = tokens.pixelFontStyle ? 10.0f : 12.0f;
    const float thumbH = tokens.pixelFontStyle ? 14.0f : 12.0f;
    auto thumb = juce::Rectangle<float> (sliderPos - thumbW * 0.5f, trackY - thumbH * 0.5f, thumbW, thumbH);
    g.setColour (tokens.textPrimary);
    if (tokens.cornerRadius > 0.5f)
        g.fillRoundedRectangle (thumb, 6.0f);
    else
        g.fillRect (thumb);
}

} // namespace rare::ui
