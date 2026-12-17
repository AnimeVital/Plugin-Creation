#include "PluginProcessor.h"
#include <ui/RareUiKit.h>
#include <ui/RareUpdateChecker.h>

namespace
{
class RareDriveEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RareDriveEditor (RareDriveProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p),
          inSlider (this, p.apvts.getParameter ("input")),
          outSlider (this, p.apvts.getParameter ("output")),
          kAttack (p.apvts, "attack", "ATTACK µs", this),
          kRelease (p.apvts, "release", "RELEASE ms", this, true),
          kMix (p.apvts, "mix", "MIX %", this),
          kScHpf (p.apvts, "scHpf", "SC HPF", this, true)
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

        inSlider.setSliderStyle (juce::Slider::LinearVertical);
        inSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
        inSlider.setColour (juce::Slider::trackColourId, rare::ui::BrandPalette::yellow);
        inSlider.setColour (juce::Slider::textBoxTextColourId, rare::ui::BrandPalette::cream);
        inSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (inSlider);
        inAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "input", inSlider);

        outSlider.setSliderStyle (juce::Slider::LinearVertical);
        outSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
        outSlider.setColour (juce::Slider::trackColourId, rare::ui::BrandPalette::cream);
        outSlider.setColour (juce::Slider::textBoxTextColourId, rare::ui::BrandPalette::cream);
        outSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (outSlider);
        outAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "output", outSlider);

        ratioBox.addItemList ({ "4:1", "8:1", "12:1", "20:1", "ALL" }, 1);
        addAndMakeVisible (ratioBox);
        ratioAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "ratio", ratioBox);

        for (auto* k : { &kAttack, &kRelease, &kMix, &kScHpf })
            addAndMakeVisible (*k);

        setSize (760, 440);
        startTimerHz (30);
    }

    ~RareDriveEditor() override { stopTimer(); setLookAndFeel (nullptr); }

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
        g.drawText ("RARE DRIVE", 76, 10, 220, 24, juce::Justification::centredLeft);

        // Edge slider labels
        g.setFont (lnf.makeFont (12.0f, true));
        g.setColour (rare::ui::BrandPalette::yellow);
        g.drawText ("INPUT", 16, 56, 84, 18, juce::Justification::centred);
        g.setColour (rare::ui::BrandPalette::cream);
        g.drawText ("OUTPUT", getWidth() - 100, 56, 84, 18, juce::Justification::centred);

        // Original Rare Horizontal GR Meter across center
        auto meterBox = getLocalBounds().withTrimmedTop (64).withTrimmedLeft (112).withTrimmedRight (112).removeFromTop (105);
        g.setColour (rare::ui::BrandPalette::ink);
        if (is8) { g.fillRect (meterBox); g.setColour (rare::ui::BrandPalette::cream); g.drawRect (meterBox, 2); }
        else { g.fillRoundedRectangle (meterBox.toFloat(), 8.0f); g.setColour (rare::ui::BrandPalette::border); g.drawRoundedRectangle (meterBox.toFloat(), 8.0f, 1.0f); }

        const float gr = std::clamp (proc.grDb.load (std::memory_order_relaxed), 0.0f, 20.0f);
        const float pct = gr / 20.0f;
        g.setColour (rare::ui::BrandPalette::cream);
        g.setFont (lnf.makeFont (12.0f, true));
        g.drawText ("GAIN REDUCTION: -" + juce::String (gr, 1) + " dB", meterBox.getX() + 12, meterBox.getY() + 8, 260, 18, juce::Justification::centredLeft);

        auto bar = meterBox.reduced (14, 0).withTrimmedTop (36).removeFromTop (36);
        g.setColour (rare::ui::BrandPalette::bg);
        g.fillRect (bar);

        if (is8)
        {
            const int segs = 20;
            const float sw = static_cast<float> (bar.getWidth()) / segs;
            const int active = static_cast<int> (std::round (pct * segs));
            for (int i = 0; i < segs; ++i)
            {
                const int fromRight = segs - 1 - i;
                g.setColour (fromRight < active ? (fromRight > 13 ? rare::ui::BrandPalette::yellow : rare::ui::BrandPalette::purple) : rare::ui::BrandPalette::border);
                g.fillRect (bar.getX() + i * sw + 2.0f, bar.getY() + 4.0f, sw - 4.0f, bar.getHeight() - 8.0f);
            }
        }
        else
        {
            const float fillW = bar.getWidth() * pct;
            g.setColour (rare::ui::BrandPalette::purple);
            g.fillRect (bar.getRight() - fillW, static_cast<float> (bar.getY() + 4), fillW, static_cast<float> (bar.getHeight() - 8));
            g.setColour (rare::ui::BrandPalette::yellow);
            g.fillRect (bar.getRight() - fillW - 2.0f, static_cast<float> (bar.getY() + 2), 3.0f, static_cast<float> (bar.getHeight() - 4));
        }
    }

    void resized() override
    {
        auto top = getLocalBounds().removeFromTop (44);
        themeBtn.setBounds (top.removeFromRight (96).reduced (8, 8));
        updateControl.setBounds (top.removeFromRight (176).reduced (4, 8));

        inSlider.setBounds (16, 78, 84, getHeight() - 96);
        outSlider.setBounds (getWidth() - 100, 78, 84, getHeight() - 96);

        auto center = getLocalBounds().withTrimmedTop (182).withTrimmedLeft (112).withTrimmedRight (112);
        ratioBox.setBounds (center.removeFromTop (36).reduced (4, 2));
        center.removeFromTop (12);
        rare::ui::LabeledKnob* knobs[] = { &kAttack, &kRelease, &kMix, &kScHpf };
        const int kw = center.getWidth() / 4;
        for (int i = 0; i < 4; ++i)
            knobs[i]->setBounds (center.getX() + i * kw, center.getY(), kw - 4, 165);
    }

private:
    void timerCallback() override { repaint(); }

    RareDriveProcessor& proc;
    rare::ui::RareLookAndFeel lnf;
    rare::ui::UpdateControl updateControl { "rare-drive", JucePlugin_VersionString };
    juce::TextButton themeBtn;
    rare::ui::AutomatableSlider inSlider, outSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inAtt, outAtt;
    juce::ComboBox ratioBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ratioAtt;
    rare::ui::LabeledKnob kAttack, kRelease, kMix, kScHpf;
};
} // namespace

RareDriveProcessor::RareDriveProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout RareDriveProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "input", 1 }, "Input",
                                                              juce::NormalisableRange<float> (-24.0f, 36.0f, 0.1f), 6.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output",
                                                              juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "attack", 1 }, "Attack",
                                                              juce::NormalisableRange<float> (20.0f, 800.0f, 1.0f, 0.5f), 120.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "release", 1 }, "Release",
                                                              juce::NormalisableRange<float> (50.0f, 1100.0f, 1.0f, 0.5f), 220.0f));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "ratio", 1 }, "Ratio",
                                                               juce::StringArray { "4:1", "8:1", "12:1", "20:1", "ALL" }, 1));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "scHpf", 1 }, "Sidechain HPF",
                                                              juce::NormalisableRange<float> (20.0f, 300.0f, 1.0f, 0.5f), 20.0f));
    return { p.begin(), p.end() };
}

void RareDriveProcessor::prepareToPlay (double sampleRate, int)
{
    sr = std::max (8000.0, sampleRate);
    envFast = envSlow = 0.0f;
    feedbackGain = 1.0f;
    scHpfL.reset(); scHpfR.reset();
    dcL.prepare (sr, 12.0); dcR.prepare (sr, 12.0);
}

bool RareDriveProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && layouts.getMainInputChannelSet() == out;
}

void RareDriveProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    if (numCh == 0 || numSamples == 0) return;

    const float inGain = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("input")->load());
    const float outGain = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());
    const float attSec = apvts.getRawParameterValue ("attack")->load() * 1e-6f;
    const float relSec = apvts.getRawParameterValue ("release")->load() * 1e-3f;
    const int ratioIdx = static_cast<int> (apvts.getRawParameterValue ("ratio")->load());
    const float mix = apvts.getRawParameterValue ("mix")->load() * 0.01f;
    const float scHz = apvts.getRawParameterValue ("scHpf")->load();

    static constexpr float ratios[] = { 4.0f, 8.0f, 12.0f, 20.0f, 30.0f };
    const float ratio = ratios[std::clamp (ratioIdx, 0, 4)];
    const bool allMode = (ratioIdx == 4);
    const float threshDb = allMode ? -24.0f : -18.0f;
    const float kneeDb = allMode ? 2.0f : 6.0f;

    const bool useSc = scHz > 22.0f;
    if (useSc)
    {
        scHpfL.setCoefficients (rare::dsp::DoubleBiquad::Type::HighPass, sr, scHz, 0.707);
        scHpfR.setCoefficients (rare::dsp::DoubleBiquad::Type::HighPass, sr, scHz, 0.707);
    }

    const float attAlpha = static_cast<float> (1.0 - std::exp (-1.0 / std::max (1.0, static_cast<double> (attSec) * sr)));
    const float relFastAlpha = static_cast<float> (1.0 - std::exp (-1.0 / std::max (1.0, static_cast<double> (relSec) * sr)));
    const float relSlowAlpha = static_cast<float> (1.0 - std::exp (-1.0 / std::max (1.0, static_cast<double> (relSec * 3.5f) * sr)));

    auto* chL = buffer.getWritePointer (0);
    auto* chR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    float maxGr = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float dryL = chL[i];
        const float dryR = chR ? chR[i] : dryL;

        const float dL = dryL * inGain;
        const float dR = dryR * inGain;

        // Feedback detector fed by compressed signal
        float detL = dL * feedbackGain;
        float detR = dR * feedbackGain;
        if (useSc) { detL = scHpfL.process (detL); detR = scHpfR.process (detR); }
        const float peak = std::max (std::abs (detL), std::abs (detR));

        envFast += (peak > envFast ? attAlpha : relFastAlpha) * (peak - envFast);
        envSlow += (peak > envSlow ? attAlpha : relSlowAlpha) * (peak - envSlow);
        const float progEnv = 0.65f * envFast + 0.35f * envSlow;

        const float envDb = juce::Decibels::gainToDecibels (std::max (1e-6f, progEnv));
        const float over = envDb - threshDb;
        float gr = 0.0f;
        if (over > -kneeDb * 0.5f)
        {
            if (over < kneeDb * 0.5f)
            {
                const float x = over + kneeDb * 0.5f;
                gr = (1.0f - 1.0f / ratio) * (x * x) / (2.0f * kneeDb);
            }
            else
            {
                gr = (1.0f - 1.0f / ratio) * over;
            }
        }
        maxGr = std::max (maxGr, gr);
        feedbackGain = juce::Decibels::decibelsToGain (-gr);

        // GR-dependent FET harmonic coloration (DC-blocked)
        const float colorAmt = (allMode ? 0.45f : 0.18f) * std::min (1.0f, gr / 12.0f);
        auto fetColor = [colorAmt] (float x) noexcept -> float {
            return std::tanh (x * (1.0f + colorAmt) + 0.12f * colorAmt * x * x);
        };

        const float wL = dcL.process (fetColor (dL * feedbackGain)) * outGain;
        const float wR = dcR.process (fetColor (dR * feedbackGain)) * outGain;

        chL[i] = dryL * (1.0f - mix) + wL * mix;
        if (chR) chR[i] = dryR * (1.0f - mix) + wR * mix;
    }

    grDb.store (maxGr, std::memory_order_relaxed);
}

void RareDriveProcessor::setCurrentProgram (int index)
{
    currentProgram = std::clamp (index, 0, getNumPrograms() - 1);
    auto setP = [this] (const char* id, float val) {
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (val));
    };
    if (currentProgram == 0) { setP ("input", 10); setP ("ratio", 0); setP ("attack", 350); setP ("release", 160); setP ("mix", 100); }
    else if (currentProgram == 1) { setP ("input", 14); setP ("ratio", 1); setP ("attack", 100); setP ("release", 280); setP ("mix", 100); }
    else if (currentProgram == 2) { setP ("input", 22); setP ("ratio", 4); setP ("attack", 40); setP ("release", 120); setP ("mix", 45); }
    else { setP ("input", 12); setP ("ratio", 2); setP ("scHpf", 110); setP ("mix", 100); }
}

const juce::String RareDriveProcessor::getProgramName (int index)
{
    static const char* names[] = { "Drum Bus Punch", "Vocal In-Your-Face", "Parallel Smash (ALL)", "808 Glue" };
    return names[std::clamp (index, 0, 3)];
}

void RareDriveProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("themeId", themeId.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void RareDriveProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (auto vt = juce::ValueTree::fromXml (*xml); vt.isValid())
        {
            themeId.store (static_cast<int> (vt.getProperty ("themeId", 0)));
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* RareDriveProcessor::createEditor() { return new RareDriveEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RareDriveProcessor(); }
