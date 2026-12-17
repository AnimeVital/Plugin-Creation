#include "PluginProcessor.h"
#include <ui/RareUiKit.h>
#include <ui/RareUpdateChecker.h>

namespace
{
class RareEqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RareEqEditor (RareEqProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p),
          kOut (p.apvts, "output", "OUT dB", this),
          kScale (p.apvts, "scale", "SCALE %", this, true),
          updateControl ("rare-eq", JucePlugin_VersionString)
    {
        setLookAndFeel (&lnf);
        lnf.setTheme (proc.themeId.load() == 1 ? rare::ui::ThemeId::EightBit : rare::ui::ThemeId::Modern);

        themeBtn.setClickingTogglesState (true);
        themeBtn.setToggleState (lnf.isEightBit(), juce::dontSendNotification);
        themeBtn.setButtonText (lnf.isEightBit() ? "8-BIT" : "MODERN");
        themeBtn.onClick = [this] {
            const bool bit = themeBtn.getToggleState();
            lnf.setTheme (bit ? rare::ui::ThemeId::EightBit : rare::ui::ThemeId::Modern);
            proc.themeId.store (bit ? 1 : 0);
            themeBtn.setButtonText (bit ? "8-BIT" : "MODERN");
            repaint();
        };
        addAndMakeVisible (themeBtn);
        addAndMakeVisible (updateControl);

        for (int i = 0; i < RareEqProcessor::kNumBands; ++i)
            bandSelector.addItem ("Band " + juce::String (i + 1), i + 1);
        bandSelector.setSelectedId (1, juce::dontSendNotification);
        bandSelector.onChange = [this] { selectBand (bandSelector.getSelectedId() - 1); };
        addAndMakeVisible (bandSelector);

        typeBox.addItemList ({ "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band-Pass", "Tilt" }, 1);
        addAndMakeVisible (typeBox);

        placeBox.addItemList ({ "Stereo", "Left", "Right", "Mid", "Side" }, 1);
        addAndMakeVisible (placeBox);

        activeBtn.setButtonText ("Band Active");
        activeBtn.setClickingTogglesState (true);
        addAndMakeVisible (activeBtn);

        addAndMakeVisible (kOut);
        addAndMakeVisible (kScale);

        selectBand (0);
        setSize (880, 480);
        startTimerHz (30);
    }

    ~RareEqEditor() override
    {
        endDragGesture();
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void selectBand (int idx)
    {
        selectedBand = std::clamp (idx, 0, RareEqProcessor::kNumBands - 1);
        const auto prefix = "b" + juce::String (selectedBand + 1) + "_";

        freqKnob = std::make_unique<rare::ui::LabeledKnob> (proc.apvts, prefix + "freq", "FREQ Hz", this);
        gainKnob = std::make_unique<rare::ui::LabeledKnob> (proc.apvts, prefix + "gain", "GAIN dB", this);
        qKnob = std::make_unique<rare::ui::LabeledKnob> (proc.apvts, prefix + "q", "Q", this, true);
        addAndMakeVisible (*freqKnob);
        addAndMakeVisible (*gainKnob);
        addAndMakeVisible (*qKnob);

        typeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, prefix + "type", typeBox);
        placeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, prefix + "place", placeBox);
        activeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, prefix + "active", activeBtn);

        resized();
        repaint();
    }

    int findBandAt (juce::Point<float> pos, juce::Rectangle<int> canvas, float maxDist = 16.0f) const
    {
        int best = -1;
        float bestDist = maxDist;
        for (int i = 0; i < RareEqProcessor::kNumBands; ++i)
        {
            const float d = bandPoint (i, canvas).getDistanceFrom (pos);
            if (d < bestDist)
            {
                bestDist = d;
                best = i;
            }
        }
        return best;
    }

    void setParamPlain (const juce::String& id, float plainVal)
    {
        if (auto* p = proc.apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (plainVal));
    }

    void endDragGesture()
    {
        if (draggingBand >= 0)
        {
            const auto prefix = "b" + juce::String (draggingBand + 1) + "_";
            if (auto* pf = proc.apvts.getParameter (prefix + "freq")) pf->endChangeGesture();
            if (auto* pg = proc.apvts.getParameter (prefix + "gain")) pg->endChangeGesture();
            draggingBand = -1;
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        auto canvas = getCanvasRect();
        const int prev = hoveredBand;
        hoveredBand = canvas.contains (e.getPosition()) ? findBandAt (e.position, canvas) : -1;
        setMouseCursor (hoveredBand >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        if (hoveredBand != prev)
            repaint();
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (hoveredBand != -1)
        {
            hoveredBand = -1;
            setMouseCursor (juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto canvas = getCanvasRect();
        if (! canvas.contains (e.getPosition())) return;

        const int hit = findBandAt (e.position, canvas);
        if (hit < 0) return;

        bandSelector.setSelectedId (hit + 1, juce::sendNotificationSync);

        if (e.mods.isPopupMenu())
        {
            showBandTypeMenu (hit);
            return;
        }

        // Start drag: horizontal = frequency, vertical = gain
        const auto prefix = "b" + juce::String (hit + 1) + "_";
        if (auto* pa = proc.apvts.getParameter (prefix + "active"))
        {
            if (pa->getValue() < 0.5f)
            {
                pa->beginChangeGesture();
                pa->setValueNotifyingHost (1.0f);
                pa->endChangeGesture();
            }
        }
        if (auto* pf = proc.apvts.getParameter (prefix + "freq")) pf->beginChangeGesture();
        if (auto* pg = proc.apvts.getParameter (prefix + "gain")) pg->beginChangeGesture();
        draggingBand = hit;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (draggingBand < 0) return;
        auto canvas = getCanvasRect();
        const auto prefix = "b" + juce::String (draggingBand + 1) + "_";
        const float freq = xToFreq (e.position.x, canvas);
        const float gain = yToGain (e.position.y, canvas);
        setParamPlain (prefix + "freq", freq);
        setParamPlain (prefix + "gain", gain);
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        endDragGesture();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        auto canvas = getCanvasRect();
        if (! canvas.contains (e.getPosition()) || std::abs (wheel.deltaY) < 1.0e-5f)
        {
            juce::AudioProcessorEditor::mouseWheelMove (e, wheel);
            return;
        }

        int target = findBandAt (e.position, canvas);
        if (target >= 0 && target != selectedBand)
            bandSelector.setSelectedId (target + 1, juce::sendNotificationSync);
        if (target < 0)
            target = selectedBand;

        const auto prefix = "b" + juce::String (target + 1) + "_";
        if (auto* pq = proc.apvts.getParameter (prefix + "q"))
        {
            const float cur = proc.apvts.getRawParameterValue (prefix + "q")->load();
            const float factor = wheel.deltaY > 0.0f ? 1.12f : (1.0f / 1.12f);
            const auto range = pq->getNormalisableRange();
            const float next = std::clamp (cur * factor, range.start, range.end);
            pq->beginChangeGesture();
            pq->setValueNotifyingHost (pq->convertTo0to1 (next));
            pq->endChangeGesture();
            repaint();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        auto canvas = getCanvasRect();
        if (! canvas.contains (e.getPosition())) return;

        const int hit = findBandAt (e.position, canvas);
        if (hit >= 0)
        {
            // Double-click existing band: reset gain to 0 dB and Q to default
            bandSelector.setSelectedId (hit + 1, juce::sendNotificationSync);
            const auto prefix = "b" + juce::String (hit + 1) + "_";
            if (auto* pg = proc.apvts.getParameter (prefix + "gain"))
            {
                pg->beginChangeGesture();
                pg->setValueNotifyingHost (pg->convertTo0to1 (0.0f));
                pg->endChangeGesture();
            }
            if (auto* pq = proc.apvts.getParameter (prefix + "q"))
            {
                pq->beginChangeGesture();
                pq->setValueNotifyingHost (pq->getDefaultValue());
                pq->endChangeGesture();
            }
            repaint();
            return;
        }

        // Double-click empty spectrum: activate the first inactive band at this freq & gain
        int target = -1;
        for (int i = 0; i < RareEqProcessor::kNumBands; ++i)
        {
            const auto p = "b" + juce::String (i + 1) + "_active";
            if (proc.apvts.getRawParameterValue (p)->load() < 0.5f)
            {
                target = i;
                break;
            }
        }
        if (target < 0)
            target = selectedBand;

        const auto prefix = "b" + juce::String (target + 1) + "_";
        if (auto* pa = proc.apvts.getParameter (prefix + "active"))
        {
            pa->beginChangeGesture();
            pa->setValueNotifyingHost (1.0f);
            pa->endChangeGesture();
        }
        if (auto* pf = proc.apvts.getParameter (prefix + "freq"))
        {
            pf->beginChangeGesture();
            pf->setValueNotifyingHost (pf->convertTo0to1 (xToFreq (e.position.x, canvas)));
            pf->endChangeGesture();
        }
        if (auto* pg = proc.apvts.getParameter (prefix + "gain"))
        {
            pg->beginChangeGesture();
            pg->setValueNotifyingHost (pg->convertTo0to1 (yToGain (e.position.y, canvas)));
            pg->endChangeGesture();
        }
        bandSelector.setSelectedId (target + 1, juce::sendNotificationSync);
        repaint();
    }

    void showBandTypeMenu (int bandIdx)
    {
        const auto prefix = "b" + juce::String (bandIdx + 1) + "_";
        const int curType = static_cast<int> (std::lround (proc.apvts.getRawParameterValue (prefix + "type")->load()));
        const bool isActive = proc.apvts.getRawParameterValue (prefix + "active")->load() > 0.5f;

        static const juce::StringArray kTypes { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band-Pass", "Tilt" };
        juce::PopupMenu menu;
        menu.addSectionHeader ("Band " + juce::String (bandIdx + 1) + " Type");
        for (int t = 0; t < kTypes.size(); ++t)
            menu.addItem (100 + t, kTypes[t], true, t == curType);
        menu.addSeparator();
        menu.addItem (200, "Reset Gain & Q");
        menu.addItem (201, isActive ? "Disable Band" : "Enable Band");
        menu.addSeparator();
        menu.addItem (202, "DAW Automation (Gain)...");

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                            [this, bandIdx, prefix, isActive] (int result) {
                                if (result >= 100 && result < 108)
                                {
                                    if (auto* pt = proc.apvts.getParameter (prefix + "type"))
                                    {
                                        pt->beginChangeGesture();
                                        pt->setValueNotifyingHost (pt->convertTo0to1 (static_cast<float> (result - 100)));
                                        pt->endChangeGesture();
                                    }
                                    repaint();
                                }
                                else if (result == 200)
                                {
                                    if (auto* pg = proc.apvts.getParameter (prefix + "gain"))
                                    {
                                        pg->beginChangeGesture();
                                        pg->setValueNotifyingHost (pg->convertTo0to1 (0.0f));
                                        pg->endChangeGesture();
                                    }
                                    if (auto* pq = proc.apvts.getParameter (prefix + "q"))
                                    {
                                        pq->beginChangeGesture();
                                        pq->setValueNotifyingHost (pq->getDefaultValue());
                                        pq->endChangeGesture();
                                    }
                                    repaint();
                                }
                                else if (result == 201)
                                {
                                    if (auto* pa = proc.apvts.getParameter (prefix + "active"))
                                    {
                                        pa->beginChangeGesture();
                                        pa->setValueNotifyingHost (isActive ? 0.0f : 1.0f);
                                        pa->endChangeGesture();
                                    }
                                    repaint();
                                }
                                else if (result == 202)
                                {
                                    rare::ui::showParameterContextMenu (this, this, proc.apvts.getParameter (prefix + "gain"));
                                }
                            });
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (rare::ui::BrandPalette::bg);
        const bool is8 = lnf.isEightBit();

        auto header = getLocalBounds().removeFromTop (44);
        g.setColour (rare::ui::BrandPalette::ink);
        g.fillRect (header);
        g.setColour (rare::ui::BrandPalette::purple);
        g.fillRect (14, 11, 52, 22);
        g.setColour (rare::ui::BrandPalette::cream);
        g.setFont (lnf.makeFont (12.0f, true));
        g.drawText ("RARE", 14, 11, 52, 22, juce::Justification::centred);
        g.setFont (lnf.makeFont (16.0f, true));
        g.drawText ("RARE EQ", 76, 10, 200, 24, juce::Justification::centredLeft);

        auto canvas = getCanvasRect();
        g.setColour (rare::ui::BrandPalette::ink);
        if (is8) { g.fillRect (canvas); g.setColour (rare::ui::BrandPalette::cream); g.drawRect (canvas, 2); }
        else { g.fillRoundedRectangle (canvas.toFloat(), 8.0f); g.setColour (rare::ui::BrandPalette::border); g.drawRoundedRectangle (canvas.toFloat(), 8.0f, 1.0f); }

        // Grid
        g.setColour (rare::ui::BrandPalette::border.withAlpha (0.65f));
        for (double f : { 50.0, 100.0, 250.0, 1000.0, 4000.0, 10000.0 })
        {
            const float x = freqToX (f, canvas);
            g.drawVerticalLine (static_cast<int> (x), static_cast<float> (canvas.getY() + 4), static_cast<float> (canvas.getBottom() - 4));
        }
        g.drawHorizontalLine (canvas.getCentreY(), static_cast<float> (canvas.getX() + 4), static_cast<float> (canvas.getRight() - 4));

        // Live spectrum background
        g.setColour (rare::ui::BrandPalette::purple.withAlpha (0.24f));
        const float bw = static_cast<float> (canvas.getWidth() - 12) / 64.0f;
        for (int i = 0; i < 64; ++i)
        {
            const float mag = std::clamp (proc.spectrumBins[static_cast<size_t> (i)].load (std::memory_order_relaxed), 0.0f, 1.0f);
            const float bh = mag * (canvas.getHeight() - 16.0f);
            g.fillRect (canvas.getX() + 6.0f + i * bw, canvas.getBottom() - 6.0f - bh, bw - (is8 ? 2.0f : 0.5f), bh);
        }

        // Combined EQ response curve
        const int steps = is8 ? 48 : 180;
        juce::Path curve;
        float prevY = static_cast<float> (canvas.getCentreY());
        for (int i = 0; i <= steps; ++i)
        {
            const double t = static_cast<double> (i) / steps;
            const double f = std::pow (10.0, std::log10 (20.0) + t * (std::log10 (20000.0) - std::log10 (20.0)));
            const float x = canvas.getX() + 6.0f + static_cast<float> (t) * (canvas.getWidth() - 12.0f);
            const float y = gainToY (static_cast<float> (proc.evaluateCombinedMagnitudeDb (f)), canvas);
            if (i == 0) curve.startNewSubPath (x, y);
            else if (is8) { curve.lineTo (x, prevY); curve.lineTo (x, y); }
            else curve.lineTo (x, y);
            prevY = y;
        }
        g.setColour (rare::ui::BrandPalette::cream);
        g.strokePath (curve, juce::PathStrokeType (is8 ? 2.8f : 2.2f));

        // Draggable Rare nodes: yellow diamond (Modern) or pixel square (8-bit)
        for (int i = 0; i < RareEqProcessor::kNumBands; ++i)
        {
            const auto pt = bandPoint (i, canvas);
            const bool sel = (i == selectedBand);
            const bool hov = (i == hoveredBand || i == draggingBand);
            const bool act = proc.apvts.getRawParameterValue ("b" + juce::String (i + 1) + "_active")->load() > 0.5f;

            if (hov)
            {
                g.setColour (rare::ui::BrandPalette::yellow.withAlpha (0.22f));
                if (is8) g.fillRect (pt.x - 10.0f, pt.y - 10.0f, 20.0f, 20.0f);
                else g.fillEllipse (pt.x - 13.0f, pt.y - 13.0f, 26.0f, 26.0f);
            }

            g.setColour (sel ? rare::ui::BrandPalette::yellow : (act ? rare::ui::BrandPalette::cream : rare::ui::BrandPalette::muted));

            if (is8)
            {
                const float sz = (sel || hov) ? 12.0f : 8.0f;
                g.fillRect (pt.x - sz * 0.5f, pt.y - sz * 0.5f, sz, sz);
                if (sel) { g.setColour (rare::ui::BrandPalette::purple); g.drawRect (pt.x - sz * 0.5f, pt.y - sz * 0.5f, sz, sz, 2.0f); }
            }
            else
            {
                const float r = (sel || hov) ? 9.0f : 6.5f;
                juce::Path diamond;
                diamond.startNewSubPath (pt.x, pt.y - r);
                diamond.lineTo (pt.x + r, pt.y);
                diamond.lineTo (pt.x, pt.y + r);
                diamond.lineTo (pt.x - r, pt.y);
                diamond.closeSubPath();
                g.fillPath (diamond);
                if (sel) { g.setColour (rare::ui::BrandPalette::purple); g.strokePath (diamond, juce::PathStrokeType (2.0f)); }
            }

            g.setColour (rare::ui::BrandPalette::bg);
            g.setFont (lnf.makeFont (9.0f, true));
            g.drawText (juce::String (i + 1), static_cast<int> (pt.x - 8), static_cast<int> (pt.y - 6), 16, 12, juce::Justification::centred);
        }

        // Live Rare telemetry chip on active drag/hover
        const int inspectBand = draggingBand >= 0 ? draggingBand : hoveredBand;
        if (inspectBand >= 0)
        {
            const auto pre = "b" + juce::String (inspectBand + 1) + "_";
            const float f = proc.apvts.getRawParameterValue (pre + "freq")->load();
            const float db = proc.apvts.getRawParameterValue (pre + "gain")->load();
            const float q = proc.apvts.getRawParameterValue (pre + "q")->load();
            const auto fStr = f >= 1000.0f ? (juce::String (f / 1000.0f, 2) + " kHz") : (juce::String (static_cast<int> (std::lround (f))) + " Hz");
            const auto gStr = (db >= 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
            const auto chipText = "B" + juce::String (inspectBand + 1) + "  " + fStr + "  " + gStr + "  Q " + juce::String (q, 2);

            auto chip = juce::Rectangle<int> (canvas.getX() + 10, canvas.getY() + 8, 250, 22);
            g.setColour (rare::ui::BrandPalette::bg.withAlpha (0.9f));
            g.fillRect (chip);
            g.setColour (rare::ui::BrandPalette::purple);
            g.drawRect (chip, 1);
            g.setColour (rare::ui::BrandPalette::yellow);
            g.setFont (lnf.makeFont (10.5f, true));
            g.drawText (chipText, chip.reduced (6, 0), juce::Justification::centredLeft);
        }

        // Right inspector panel background
        auto right = getLocalBounds().withTrimmedTop (52).removeFromRight (210).reduced (8, 8);
        g.setColour (rare::ui::BrandPalette::ink);
        if (is8) { g.fillRect (right); g.setColour (rare::ui::BrandPalette::cream); g.drawRect (right, 2); }
        else { g.fillRoundedRectangle (right.toFloat(), 8.0f); g.setColour (rare::ui::BrandPalette::border); g.drawRoundedRectangle (right.toFloat(), 8.0f, 1.0f); }
    }

    void resized() override
    {
        auto top = getLocalBounds().removeFromTop (44);
        themeBtn.setBounds (top.removeFromRight (96).reduced (8, 8));
        updateControl.setBounds (top.removeFromRight (176).reduced (4, 8));

        // Slim right-side inspector rail (original Rare placement)
        auto right = getLocalBounds().withTrimmedTop (52).removeFromRight (210).reduced (16, 16);
        bandSelector.setBounds (right.removeFromTop (28));
        right.removeFromTop (6);
        activeBtn.setBounds (right.removeFromTop (26));
        right.removeFromTop (6);
        typeBox.setBounds (right.removeFromTop (26));
        right.removeFromTop (6);
        placeBox.setBounds (right.removeFromTop (26));
        right.removeFromTop (10);

        auto row1 = right.removeFromTop (96);
        if (freqKnob) freqKnob->setBounds (row1.removeFromLeft (row1.getWidth() / 2));
        if (gainKnob) gainKnob->setBounds (row1);

        auto row2 = right.removeFromTop (96);
        if (qKnob) qKnob->setBounds (row2.removeFromLeft (row2.getWidth() / 2));
        kScale.setBounds (row2);

        kOut.setBounds (right.removeFromTop (90));
    }

private:
    juce::Rectangle<int> getCanvasRect() const
    {
        return getLocalBounds().withTrimmedTop (52).withTrimmedRight (212).reduced (12, 8);
    }

    static float freqToX (double freq, juce::Rectangle<int> c)
    {
        const double t = (std::log10 (std::clamp (freq, 20.0, 20000.0)) - std::log10 (20.0)) / (std::log10 (20000.0) - std::log10 (20.0));
        return c.getX() + 6.0f + static_cast<float> (t) * (c.getWidth() - 12.0f);
    }

    static float xToFreq (float x, juce::Rectangle<int> c)
    {
        const double w = std::max (1.0, static_cast<double> (c.getWidth() - 12));
        const double t = std::clamp ((static_cast<double> (x) - (c.getX() + 6.0)) / w, 0.0, 1.0);
        return static_cast<float> (std::pow (10.0, std::log10 (20.0) + t * (std::log10 (20000.0) - std::log10 (20.0))));
    }

    static float gainToY (float gainDb, juce::Rectangle<int> c)
    {
        return c.getCentreY() - (std::clamp (gainDb, -24.0f, 24.0f) / 24.0f) * (c.getHeight() * 0.44f);
    }

    static float yToGain (float y, juce::Rectangle<int> c)
    {
        const float halfH = std::max (1.0f, c.getHeight() * 0.44f);
        return std::clamp (((c.getCentreY() - y) / halfH) * 24.0f, -24.0f, 24.0f);
    }

    juce::Point<float> bandPoint (int idx, juce::Rectangle<int> c) const
    {
        const auto prefix = "b" + juce::String (idx + 1) + "_";
        const float f = proc.apvts.getRawParameterValue (prefix + "freq")->load();
        const float g = proc.apvts.getRawParameterValue (prefix + "gain")->load();
        return { freqToX (f, c), gainToY (g, c) };
    }

    void timerCallback() override { repaint(); }

    RareEqProcessor& proc;
    rare::ui::RareLookAndFeel lnf;
    juce::TextButton themeBtn, activeBtn;
    juce::ComboBox bandSelector, typeBox, placeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt, placeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> activeAtt;
    std::unique_ptr<rare::ui::LabeledKnob> freqKnob, gainKnob, qKnob;
    rare::ui::LabeledKnob kOut, kScale;
    rare::ui::UpdateControl updateControl;
    int selectedBand = 0;
    int draggingBand = -1;
    int hoveredBand = -1;
};
} // namespace

RareEqProcessor::RareEqProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout RareEqProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    static constexpr float defFreqs[kNumBands] = { 45.0f, 110.0f, 320.0f, 800.0f, 1800.0f, 4200.0f, 8500.0f, 14000.0f };
    for (int i = 0; i < kNumBands; ++i)
    {
        const auto pre = "b" + juce::String (i + 1) + "_";
        const auto lbl = "Band " + juce::String (i + 1) + " ";
        p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { pre + "active", 1 }, lbl + "Active", i == 1 || i == 4 || i == 6));
        p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { pre + "freq", 1 }, lbl + "Freq",
                                                                  juce::NormalisableRange<float> (15.0f, 22000.0f, 0.5f, 0.25f), defFreqs[i]));
        p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { pre + "gain", 1 }, lbl + "Gain",
                                                                  juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));
        p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { pre + "q", 1 }, lbl + "Q",
                                                                  juce::NormalisableRange<float> (0.2f, 18.0f, 0.01f, 0.4f), 1.0f));
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { pre + "type", 1 }, lbl + "Type",
                                                                   juce::StringArray { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band-Pass", "Tilt" },
                                                                   i == 0 ? 3 : (i == 1 ? 1 : (i == 7 ? 2 : 0))));
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { pre + "place", 1 }, lbl + "Placement",
                                                                   juce::StringArray { "Stereo", "Left", "Right", "Mid", "Side" }, 0));
    }
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "scale", 1 }, "Scale",
                                                              juce::NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output",
                                                              juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));
    return { p.begin(), p.end() };
}

rare::dsp::DoubleBiquad::Type RareEqProcessor::mapType (int idx) noexcept
{
    switch (idx)
    {
        case 0: return rare::dsp::DoubleBiquad::Type::Bell;
        case 1: return rare::dsp::DoubleBiquad::Type::LowShelf;
        case 2: return rare::dsp::DoubleBiquad::Type::HighShelf;
        case 3: return rare::dsp::DoubleBiquad::Type::HighPass;
        case 4: return rare::dsp::DoubleBiquad::Type::LowPass;
        case 5: return rare::dsp::DoubleBiquad::Type::Notch;
        case 6: return rare::dsp::DoubleBiquad::Type::BandPass;
        case 7: return rare::dsp::DoubleBiquad::Type::Tilt;
        default: return rare::dsp::DoubleBiquad::Type::Bell;
    }
}

double RareEqProcessor::evaluateCombinedMagnitudeDb (double freqHz) const noexcept
{
    double total = 0.0;
    for (int i = 0; i < kNumBands; ++i)
    {
        const auto pre = "b" + juce::String (i + 1) + "_";
        if (apvts.getRawParameterValue (pre + "active")->load() > 0.5f)
            total += filtersL[static_cast<size_t> (i)].magnitudeDb (freqHz, sr);
    }
    return total;
}

void RareEqProcessor::prepareToPlay (double sampleRate, int)
{
    sr = std::max (8000.0, sampleRate);
    for (int i = 0; i < kNumBands; ++i) { filtersL[static_cast<size_t> (i)].reset(); filtersR[static_cast<size_t> (i)].reset(); }
    fftIdx = 0;
}

bool RareEqProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && layouts.getMainInputChannelSet() == out;
}

void RareEqProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    if (numCh == 0 || numSamples == 0) return;

    const float scale = apvts.getRawParameterValue ("scale")->load() * 0.01f;
    const float outGain = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());

    struct BandCfg { bool active; int place; };
    std::array<BandCfg, kNumBands> cfg {};
    bool anyActive = false;

    for (int b = 0; b < kNumBands; ++b)
    {
        const auto pre = "b" + juce::String (b + 1) + "_";
        const bool act = apvts.getRawParameterValue (pre + "active")->load() > 0.5f;
        const float freq = apvts.getRawParameterValue (pre + "freq")->load();
        const float gain = apvts.getRawParameterValue (pre + "gain")->load() * scale;
        const float q = apvts.getRawParameterValue (pre + "q")->load();
        const int type = static_cast<int> (apvts.getRawParameterValue (pre + "type")->load());
        const int place = static_cast<int> (apvts.getRawParameterValue (pre + "place")->load());

        cfg[static_cast<size_t> (b)] = { act, place };
        if (act)
        {
            anyActive = true;
            const auto t = mapType (type);
            filtersL[static_cast<size_t> (b)].setCoefficients (t, sr, freq, q, gain);
            filtersR[static_cast<size_t> (b)].setCoefficients (t, sr, freq, q, gain);
        }
    }

    auto* chL = buffer.getWritePointer (0);
    auto* chR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    if (anyActive)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            float l = chL[i];
            float r = chR ? chR[i] : l;
            for (int b = 0; b < kNumBands; ++b)
            {
                if (! cfg[static_cast<size_t> (b)].active) continue;
                const int pl = cfg[static_cast<size_t> (b)].place;
                if (pl == 0) { l = filtersL[static_cast<size_t> (b)].process (l); r = filtersR[static_cast<size_t> (b)].process (r); }
                else if (pl == 1) { l = filtersL[static_cast<size_t> (b)].process (l); }
                else if (pl == 2) { r = filtersR[static_cast<size_t> (b)].process (r); }
                else
                {
                    float m = 0.5f * (l + r), s = 0.5f * (l - r);
                    if (pl == 3) m = filtersL[static_cast<size_t> (b)].process (m);
                    else s = filtersR[static_cast<size_t> (b)].process (s);
                    l = m + s; r = m - s;
                }
            }
            chL[i] = l * outGain;
            if (chR) chR[i] = r * outGain;
        }
    }
    else if (std::abs (outGain - 1.0f) > 1e-5f)
    {
        buffer.applyGain (outGain);
    }

    // Feed live spectrum FFT
    for (int i = 0; i < numSamples; ++i)
    {
        fftFifo[static_cast<size_t> (fftIdx++)] = chL[i];
        if (fftIdx == 1024)
        {
            fftIdx = 0;
            std::fill (fftWork.begin(), fftWork.end(), 0.0f);
            for (size_t k = 0; k < 1024; ++k)
                fftWork[k] = fftFifo[k] * (0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * static_cast<float> (k) / 1023.0f));
            fft.performFrequencyOnlyForwardTransform (fftWork.data());
            for (size_t b = 0; b < 64; ++b)
            {
                const size_t bin = std::clamp<size_t> (static_cast<size_t> (std::pow (511.0, static_cast<double> (b) / 63.0)), 1, 511);
                const float db = juce::Decibels::gainToDecibels (fftWork[bin] / 256.0f, -80.0f);
                const float norm = std::clamp ((db + 72.0f) / 72.0f, 0.0f, 1.0f);
                const float prev = spectrumBins[b].load (std::memory_order_relaxed);
                spectrumBins[b].store (prev * 0.72f + norm * 0.28f, std::memory_order_relaxed);
            }
        }
    }
}

void RareEqProcessor::setCurrentProgram (int index)
{
    currentProgram = std::clamp (index, 0, getNumPrograms() - 1);
    auto setP = [this] (const juce::String& id, float val) {
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (val));
    };
    if (currentProgram == 0) { setP ("b1_active", 1); setP ("b1_freq", 80); setP ("b5_active", 1); setP ("b5_gain", -3.0f); setP ("b8_active", 1); setP ("b8_gain", 2.5f); }
    else if (currentProgram == 1) { setP ("b2_active", 1); setP ("b2_freq", 65); setP ("b2_gain", 3.5f); }
    else if (currentProgram == 2) { setP ("b8_active", 1); setP ("b8_type", 7); setP ("b8_gain", 2.0f); }
    else { setP ("b1_active", 1); setP ("b1_freq", 300); setP ("b8_active", 1); setP ("b8_type", 4); setP ("b8_freq", 3200); }
}

const juce::String RareEqProcessor::getProgramName (int index)
{
    static const char* names[] = { "Vocal Air & Cleanup", "808 Low-End Sculpt", "Master Tilt", "Lo-Fi Radio Band" };
    return names[std::clamp (index, 0, 3)];
}

void RareEqProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("themeId", themeId.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void RareEqProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (auto vt = juce::ValueTree::fromXml (*xml); vt.isValid())
        {
            themeId.store (static_cast<int> (vt.getProperty ("themeId", 0)));
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* RareEqProcessor::createEditor() { return new RareEqEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RareEqProcessor(); }
