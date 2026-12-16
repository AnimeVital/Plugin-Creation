#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace rare::ui
{

enum class ThemeId : int
{
    Modern   = 0,
    EightBit = 1
};

struct BrandPalette
{
    static inline const juce::Colour bg       { 0xFF080808 };
    static inline const juce::Colour ink      { 0xFF15110E };
    static inline const juce::Colour cream    { 0xFFEADFC2 };
    static inline const juce::Colour yellow   { 0xFFF5C518 };
    static inline const juce::Colour purple   { 0xFF7B3FC4 };
    static inline const juce::Colour muted    { 0xFF9A9080 };
    static inline const juce::Colour border   { 0xFF2B2420 };
};

/**
 * Shows the native DAW automation context menu (VST3 IContextMenu / CLAP / AU host menu)
 * via JUCE 8's AudioProcessorEditor::HostContext::getContextMenuForParameter(param).
 * Falls back to a clean Rare menu (Reset to Default) when the host doesn't supply one.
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
        auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                              static_cast<float> (width), static_cast<float> (height)).reduced (4.0f);
        auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        auto cx = bounds.getCentreX();
        auto cy = bounds.getCentreY();
        auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
        if (accent.isTransparent())
            accent = BrandPalette::yellow;

        if (isEightBit())
        {
            auto sq = juce::Rectangle<float> (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
            g.setColour (BrandPalette::ink);
            g.fillRect (sq);
            g.setColour (BrandPalette::cream);
            g.drawRect (sq, 2.0f);

            // Pixel fill bar at bottom of knob
            auto barW = (sq.getWidth() - 8.0f) * sliderPos;
            g.setColour (accent);
            g.fillRect (sq.getX() + 4.0f, sq.getBottom() - 8.0f, barW, 4.0f);

            // Pixel pointer
            auto px = cx + std::cos (angle - juce::MathConstants<float>::halfPi) * (radius * 0.55f);
            auto py = cy + std::sin (angle - juce::MathConstants<float>::halfPi) * (radius * 0.55f);
            g.setColour (BrandPalette::yellow);
            g.fillRect (std::round (px) - 3.0f, std::round (py) - 3.0f, 6.0f, 6.0f);
        }
        else
        {
            g.setColour (BrandPalette::ink);
            g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

            juce::Path bgArc;
            bgArc.addCentredArc (cx, cy, radius - 2.5f, radius - 2.5f, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
            g.setColour (BrandPalette::border);
            g.strokePath (bgArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            juce::Path valArc;
            valArc.addCentredArc (cx, cy, radius - 2.5f, radius - 2.5f, 0.0f, rotaryStartAngle, angle, true);
            g.setColour (accent);
            g.strokePath (valArc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            auto px = cx + std::cos (angle - juce::MathConstants<float>::halfPi) * (radius * 0.65f);
            auto py = cy + std::sin (angle - juce::MathConstants<float>::halfPi) * (radius * 0.65f);
            g.setColour (BrandPalette::cream);
            g.drawLine (cx, cy, px, py, 2.0f);
        }
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        juce::ignoreUnused (minSliderPos, maxSliderPos);
        auto accent = slider.findColour (juce::Slider::trackColourId);
        if (accent.isTransparent())
            accent = BrandPalette::yellow;

        if (style == juce::Slider::LinearVertical)
        {
            auto trackW = isEightBit() ? 10.0f : 6.0f;
            auto trackX = x + (width - trackW) * 0.5f;
            g.setColour (BrandPalette::bg);
            g.fillRect (trackX, static_cast<float> (y), trackW, static_cast<float> (height));
            if (isEightBit())
            {
                g.setColour (BrandPalette::cream);
                g.drawRect (trackX, static_cast<float> (y), trackW, static_cast<float> (height), 1.5f);
            }
            g.setColour (accent);
            g.fillRect (trackX, sliderPos, trackW, static_cast<float> (y + height) - sliderPos);

            auto thumbH = isEightBit() ? 10.0f : 12.0f;
            auto thumbW = juce::jmin (static_cast<float> (width) - 4.0f, 24.0f);
            g.setColour (isEightBit() ? BrandPalette::yellow : BrandPalette::cream);
            g.fillRect (x + (width - thumbW) * 0.5f, sliderPos - thumbH * 0.5f, thumbW, thumbH);
        }
        else
        {
            auto trackH = isEightBit() ? 10.0f : 6.0f;
            auto trackY = y + (height - trackH) * 0.5f;
            g.setColour (BrandPalette::bg);
            g.fillRect (static_cast<float> (x), trackY, static_cast<float> (width), trackH);
            g.setColour (accent);
            g.fillRect (static_cast<float> (x), trackY, sliderPos - static_cast<float> (x), trackH);
            g.setColour (BrandPalette::cream);
            g.fillRect (sliderPos - 4.0f, trackY - 3.0f, 8.0f, trackH + 6.0f);
        }
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour&, bool isHighlighted, bool isDown) override
    {
        auto b = button.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = button.getToggleState();
        auto bg = on ? BrandPalette::yellow : BrandPalette::ink;
        if (isDown) bg = bg.darker (0.15f);
        else if (isHighlighted) bg = bg.brighter (0.1f);

        g.setColour (bg);
        if (isEightBit())
        {
            g.fillRect (b);
            g.setColour (on ? BrandPalette::purple : BrandPalette::cream);
            g.drawRect (b, 2.0f);
        }
        else
        {
            g.fillRoundedRectangle (b, 5.0f);
            g.setColour (on ? BrandPalette::yellow : BrandPalette::border);
            g.drawRoundedRectangle (b, 5.0f, 1.0f);
        }
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool) override
    {
        g.setFont (makeFont (isEightBit() ? 11.0f : 12.0f, true));
        g.setColour (button.getToggleState() ? BrandPalette::bg : BrandPalette::cream);
        g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (4, 2),
                          juce::Justification::centred, 1);
    }

private:
    ThemeId theme = ThemeId::Modern;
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
 * Labeled rotary knob wired to APVTS + right-click DAW automation.
 */
class LabeledKnob : public juce::Component
{
public:
    LabeledKnob (juce::AudioProcessorValueTreeState& apvts,
                 const juce::String& paramId,
                 const juce::String& displayName,
                 juce::AudioProcessorEditor* editor,
                 bool purpleAccent = false)
        : slider (editor, apvts.getParameter (paramId))
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
        slider.setColour (juce::Slider::rotarySliderFillColourId,
                          purpleAccent ? BrandPalette::purple : BrandPalette::yellow);
        slider.setColour (juce::Slider::textBoxTextColourId, BrandPalette::cream);
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (slider);

        label.setText (displayName, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setColour (juce::Label::textColourId, BrandPalette::cream);
        addAndMakeVisible (label);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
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
