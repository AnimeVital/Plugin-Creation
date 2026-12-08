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
                                      bool highlighted)
{
    const auto fill = t.bgPanel;
    const auto border = highlighted ? t.borderAccent : t.border;

    if (t.cornerRadius > 0.5f)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, t.cornerRadius);
        g.setColour (border);
        g.drawRoundedRectangle (bounds.reduced (0.5f), t.cornerRadius, t.borderThickness);
    }
    else
    {
        g.setColour (fill);
        g.fillRect (bounds);
        // Retro beveled outer + inner pixel border for 8-bit look
        g.setColour (border);
        g.drawRect (bounds, t.borderThickness);
        g.setColour (t.bgPanelElevated);
        g.drawHorizontalLine (static_cast<int> (bounds.getY() + t.borderThickness),
                              bounds.getX() + t.borderThickness,
                              bounds.getRight() - t.borderThickness);
    }
}

void RareLookAndFeel::drawCrtOverlayIfEnabled (juce::Graphics& g,
                                               juce::Rectangle<int> bounds,
                                               const DesignTokens& t)
{
    if (! t.crtScanlines)
        return;

    g.setColour (juce::Colours::black.withAlpha (0.14f));
    for (int y = bounds.getY(); y < bounds.getBottom(); y += 3)
        g.fillRect (bounds.getX(), y, bounds.getWidth(), 1);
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
        g.setColour (baseColour);
        g.fillRoundedRectangle (bounds, std::min (6.0f, tokens.cornerRadius));
        g.setColour (toggled ? baseColour.brighter (0.35f) : tokens.border);
        g.drawRoundedRectangle (bounds, std::min (6.0f, tokens.cornerRadius), tokens.borderThickness);
    }
    else
    {
        g.setColour (baseColour);
        g.fillRect (bounds);
        g.setColour (toggled ? tokens.textPrimary : tokens.border);
        g.drawRect (bounds, tokens.borderThickness);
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
                      button.getLocalBounds().reduced (4, 2),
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
        g.drawRoundedRectangle (bounds, 5.0f, tokens.borderThickness);
    }
    else
    {
        g.fillRect (bounds);
        g.setColour (tokens.border);
        g.drawRect (bounds, tokens.borderThickness);
    }

    // Small chevron arrow
    const float cx = static_cast<float> (width) - 12.0f;
    const float cy = static_cast<float> (height) * 0.5f;
    juce::Path arrow;
    arrow.startNewSubPath (cx - 4.0f, cy - 2.0f);
    arrow.lineTo (cx, cy + 3.0f);
    arrow.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (tokens.textSecondary);
    g.strokePath (arrow, juce::PathStrokeType (1.5f));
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
