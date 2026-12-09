#pragma once

#include "DesignTokens.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace rare::ui
{

class RareLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RareLookAndFeel();

    void setTokens (const DesignTokens& newTokens);
    const DesignTokens& getTokens() const noexcept { return tokens; }

    void drawButtonBackground (juce::Graphics& g,
                               juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;

    void drawButtonText (juce::Graphics& g,
                         juce::TextButton& button,
                         bool shouldDrawButtonAsHighlighted,
                         bool shouldDrawButtonAsDown) override;

    void drawComboBox (juce::Graphics& g,
                       int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox& box) override;

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override;
    juce::Font getComboBoxFont (juce::ComboBox& box) override;

    void drawLinearSlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle style,
                           juce::Slider& slider) override;

    static void drawPanelFrame (juce::Graphics& g,
                                juce::Rectangle<float> bounds,
                                const DesignTokens& tokens,
                                bool highlighted = false,
                                juce::Colour customAccent = {});

    static void drawInstrumentWell (juce::Graphics& g,
                                    juce::Rectangle<float> bounds,
                                    const DesignTokens& tokens);

    static void drawCrtOverlayIfEnabled (juce::Graphics& g,
                                         juce::Rectangle<int> bounds,
                                         const DesignTokens& tokens);

private:
    DesignTokens tokens;
};

} // namespace rare::ui
