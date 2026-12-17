#include "PluginProcessor.h"
#include <ui/RareUiKit.h>
#include <ui/RareUpdateChecker.h>

namespace
{
class RareDuckEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RareDuckEditor (RareDuckProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p),
          kDepth (p.apvts, "depth", "DEPTH", this),
          kShape (p.apvts, "shape", "SHAPE", this),
          kSmooth (p.apvts, "smooth", "DE-CLICK", this, true),
          kThresh (p.apvts, "threshold", "THRESH", this, true),
          kTrigHz (p.apvts, "trigFreq", "TRIG Hz", this, true),
          kLook (p.apvts, "lookahead", "LOOK MS", this),
          kMix (p.apvts, "mix", "MIX", this, true),
          kOutput (p.apvts, "output", "OUTPUT", this)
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

        modeBox.addItemList ({ "Sync", "Sidechain", "Detect" }, 1);
        addAndMakeVisible (modeBox);
        modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "mode", modeBox);

        curveBox.addItemList ({ "Classic Pump", "Soft Duck", "Gate Chop", "Tight Kick" }, 1);
        addAndMakeVisible (curveBox);
        curveAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "curvePreset", curveBox);

        lenBox.addItemList ({ "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars" }, 1);
        addAndMakeVisible (lenBox);
        lenAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "length", lenBox);

        for (auto* k : { &kDepth, &kShape, &kSmooth, &kThresh, &kTrigHz, &kLook, &kMix, &kOutput })
            addAndMakeVisible (*k);

        setSize (780, 455);
        startTimerHz (30);
    }

    ~RareDuckEditor() override { stopTimer(); setLookAndFeel (nullptr); }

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
        g.drawText ("RARE DUCK", 76, 10, 220, 24, juce::Justification::centredLeft);

        auto area = getLocalBounds().withTrimmedTop (92).removeFromTop (165).reduced (16, 4);
        g.setColour (rare::ui::BrandPalette::ink);
        if (is8) { g.fillRect (area); g.setColour (rare::ui::BrandPalette::cream); g.drawRect (area, 2); }
        else { g.fillRoundedRectangle (area.toFloat(), 8.0f); g.setColour (rare::ui::BrandPalette::border); g.drawRoundedRectangle (area.toFloat(), 8.0f, 1.0f); }

        // Beat grid
        g.setColour (rare::ui::BrandPalette::purple.withAlpha (0.35f));
        for (int i = 1; i < 4; ++i)
            g.drawVerticalLine (area.getX() + (area.getWidth() * i) / 4, static_cast<float> (area.getY() + 4), static_cast<float> (area.getBottom() - 4));

        const int preset = static_cast<int> (proc.apvts.getRawParameterValue ("curvePreset")->load());
        const float depth = proc.apvts.getRawParameterValue ("depth")->load() * 0.01f;
        const float shape = proc.apvts.getRawParameterValue ("shape")->load() * 0.01f;
        const int steps = is8 ? 24 : 120;

        juce::Path p;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = static_cast<float> (i) / steps;
            const float gVal = 1.0f - depth * (1.0f - RareDuckProcessor::evaluateCurve (t, preset, shape));
            const float x = area.getX() + 6.0f + t * (area.getWidth() - 12.0f);
            const float y = area.getBottom() - 10.0f - gVal * (area.getHeight() - 20.0f);
            if (is8 && i < steps)
            {
                const float bw = (area.getWidth() - 12.0f) / steps;
                g.setColour (rare::ui::BrandPalette::purple.withAlpha (0.35f));
                g.fillRect (x, y, bw - 2.0f, static_cast<float> (area.getBottom() - 10) - y);
                g.setColour (rare::ui::BrandPalette::cream);
                g.fillRect (x, y - 2.0f, bw - 2.0f, 4.0f);
            }
            else if (! is8)
            {
                if (i == 0) p.startNewSubPath (x, y);
                else p.lineTo (x, y);
            }
        }
        if (! is8)
        {
            g.setColour (rare::ui::BrandPalette::cream);
            g.strokePath (p, juce::PathStrokeType (2.4f));
        }

        const float phase = proc.currentPhase.load (std::memory_order_relaxed);
        const float px = area.getX() + 6.0f + phase * (area.getWidth() - 12.0f);
        g.setColour (rare::ui::BrandPalette::yellow);
        g.drawVerticalLine (static_cast<int> (px), static_cast<float> (area.getY() + 4), static_cast<float> (area.getBottom() - 4));

        if (phase < 0.14f)
        {
            g.setColour (rare::ui::BrandPalette::yellow);
            g.fillRect (area.getX() + 12, area.getY() + 10, 56, 20);
            g.setColour (rare::ui::BrandPalette::bg);
            g.setFont (lnf.makeFont (11.0f, true));
            g.drawText ("KICK!", area.getX() + 12, area.getY() + 10, 56, 20, juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto top = getLocalBounds().removeFromTop (44);
        themeBtn.setBounds (top.removeFromRight (96).reduced (8, 8));
        updateControl.setBounds (top.removeFromRight (176).reduced (4, 8));

        auto bar = getLocalBounds().withTrimmedTop (50).removeFromTop (36).reduced (16, 4);
        modeBox.setBounds (bar.removeFromLeft (130));
        bar.removeFromLeft (8);
        curveBox.setBounds (bar.removeFromLeft (150));
        bar.removeFromLeft (8);
        lenBox.setBounds (bar.removeFromLeft (105));

        auto area = getLocalBounds().withTrimmedTop (265).reduced (14, 6);
        rare::ui::LabeledKnob* knobs[] = { &kDepth, &kShape, &kSmooth, &kThresh, &kTrigHz, &kLook, &kMix, &kOutput };
        const int kw = area.getWidth() / 8;
        for (int i = 0; i < 8; ++i)
            knobs[i]->setBounds (area.getX() + i * kw, area.getY(), kw - 2, 165);
    }

private:
    void timerCallback() override { repaint(); }

    RareDuckProcessor& proc;
    rare::ui::RareLookAndFeel lnf;
    rare::ui::UpdateControl updateControl { "rare-duck", JucePlugin_VersionString };
    juce::TextButton themeBtn;
    juce::ComboBox modeBox, curveBox, lenBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt, curveAtt, lenAtt;
    rare::ui::LabeledKnob kDepth, kShape, kSmooth, kThresh, kTrigHz, kLook, kMix, kOutput;
};
} // namespace

RareDuckProcessor::RareDuckProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout RareDuckProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode",
                                                               juce::StringArray { "Sync", "Sidechain", "Detect" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "curvePreset", 1 }, "Curve Preset",
                                                               juce::StringArray { "Classic Pump", "Soft Duck", "Gate Chop", "Tight Kick" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "length", 1 }, "Length",
                                                               juce::StringArray { "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars" }, 2));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "depth", 1 }, "Depth",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 75.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "shape", 1 }, "Curve Shape",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "smooth", 1 }, "Smoothing",
                                                              juce::NormalisableRange<float> (0.5f, 15.0f, 0.1f), 3.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "threshold", 1 }, "Threshold",
                                                              juce::NormalisableRange<float> (-48.0f, 0.0f, 0.1f), -18.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "trigFreq", 1 }, "Trigger Filter",
                                                              juce::NormalisableRange<float> (40.0f, 500.0f, 1.0f, 0.4f), 140.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lookahead", 1 }, "Lookahead",
                                                              juce::NormalisableRange<float> (0.0f, 10.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output",
                                                              juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    return { p.begin(), p.end() };
}

float RareDuckProcessor::evaluateCurve (float phase, int preset, float shape) noexcept
{
    const float x = std::clamp (phase, 0.0f, 1.0f);
    const float expPow = 1.0f + shape * 4.0f;
    if (preset == 2) // Gate Chop
        return (x < (0.25f + shape * 0.4f)) ? 0.0f : 1.0f;
    if (preset == 1) // Soft Duck
        return std::pow (x, 0.6f + shape * 1.4f);
    if (preset == 3) // Tight Kick
        return 1.0f - std::pow (1.0f - x, expPow * 1.5f);
    // Classic Pump
    return 1.0f - std::pow (1.0f - x, expPow);
}

void RareDuckProcessor::prepareToPlay (double sampleRate, int)
{
    sr = std::max (8000.0, sampleRate);
    const int needed = static_cast<int> (std::ceil (sr * 0.015)) + 16;
    lookSize = 1;
    while (lookSize < needed) lookSize <<= 1;
    lookMask = lookSize - 1;
    lookBufL.assign (static_cast<size_t> (lookSize), 0.0f);
    lookBufR.assign (static_cast<size_t> (lookSize), 0.0f);
    lookWrite = 0;
    smoothedGain = 1.0f;
    env = 0.0f;
    freePhase = 0.0;
    trigFilterL.reset(); trigFilterR.reset();
}

bool RareDuckProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != mainOut)
        return false;
    const auto sc = layouts.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
}

void RareDuckProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    auto mainBus = getBusBuffer (buffer, true, 0);
    const int numCh = mainBus.getNumChannels();
    const int numSamples = mainBus.getNumSamples();
    if (numCh == 0 || numSamples == 0) return;

    const int mode = static_cast<int> (apvts.getRawParameterValue ("mode")->load());
    const int preset = static_cast<int> (apvts.getRawParameterValue ("curvePreset")->load());
    const int lenIdx = static_cast<int> (apvts.getRawParameterValue ("length")->load());
    const float depth = apvts.getRawParameterValue ("depth")->load() * 0.01f;
    const float shape = apvts.getRawParameterValue ("shape")->load() * 0.01f;
    const float smoothMs = apvts.getRawParameterValue ("smooth")->load();
    const float threshLin = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("threshold")->load());
    const float trigHz = apvts.getRawParameterValue ("trigFreq")->load();
    const float lookMs = apvts.getRawParameterValue ("lookahead")->load();
    const float mix = apvts.getRawParameterValue ("mix")->load() * 0.01f;
    const float outGain = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());

    const int lookSamples = std::clamp (static_cast<int> (std::round (lookMs * 0.001 * sr)), 0, lookSize - 2);
    setLatencySamples (lookSamples);

    trigFilterL.setCoefficients (rare::dsp::DoubleBiquad::Type::LowPass, sr, trigHz, 0.707);
    trigFilterR.setCoefficients (rare::dsp::DoubleBiquad::Type::LowPass, sr, trigHz, 0.707);

    static constexpr double divBeats[] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };
    const double cycleBeats = divBeats[std::clamp (lenIdx, 0, 5)];
    double bpm = 120.0;
    double ppqStart = -1.0;
    bool hostPlaying = false;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition(); pos.hasValue())
        {
            if (pos->getBpm().hasValue()) bpm = std::clamp (*pos->getBpm(), 40.0, 240.0);
            if (pos->getPpqPosition().hasValue()) ppqStart = *pos->getPpqPosition();
            hostPlaying = pos->getIsPlaying();
        }
    }
    const double beatsPerSample = bpm / (60.0 * sr);
    const float smoothAlpha = static_cast<float> (1.0 - std::exp (-1.0 / std::max (1.0, smoothMs * 0.001 * sr)));
    const float attAlpha = static_cast<float> (1.0 - std::exp (-1.0 / (0.002 * sr)));
    const float relAlpha = static_cast<float> (1.0 - std::exp (-1.0 / (0.14 * sr)));

    const bool hasSc = (getBusCount (true) > 1 && getBus (true, 1)->isEnabled());
    auto scBus = hasSc ? getBusBuffer (buffer, true, 1) : mainBus;

    auto* chL = mainBus.getWritePointer (0);
    auto* chR = numCh > 1 ? mainBus.getWritePointer (1) : nullptr;
    const auto* scL = scBus.getReadPointer (0);
    const auto* scR = scBus.getNumChannels() > 1 ? scBus.getReadPointer (1) : scL;

    float lastPhase = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = chL[i];
        const float inR = chR ? chR[i] : inL;

        lookBufL[static_cast<size_t> (lookWrite)] = inL;
        lookBufR[static_cast<size_t> (lookWrite)] = inR;
        const int rIdx = (lookWrite - lookSamples) & lookMask;
        const float delL = lookBufL[static_cast<size_t> (rIdx)];
        const float delR = lookBufR[static_cast<size_t> (rIdx)];
        lookWrite = (lookWrite + 1) & lookMask;

        float targetGain = 1.0f;
        if (mode == 0) // Sync
        {
            double ph = 0.0;
            if (hostPlaying && ppqStart >= 0.0)
            {
                const double beatNow = ppqStart + static_cast<double> (i) * beatsPerSample;
                ph = std::fmod (beatNow / cycleBeats, 1.0);
                if (ph < 0.0) ph += 1.0;
            }
            else
            {
                freePhase = std::fmod (freePhase + beatsPerSample / cycleBeats, 1.0);
                ph = freePhase;
            }
            lastPhase = static_cast<float> (ph);
            const float curveVal = evaluateCurve (lastPhase, preset, shape);
            targetGain = 1.0f - depth * (1.0f - curveVal);
        }
        else // Sidechain or Detect
        {
            float detL = (mode == 1 && hasSc) ? scL[i] : inL;
            float detR = (mode == 1 && hasSc) ? scR[i] : inR;
            if (mode == 2)
            {
                detL = trigFilterL.process (detL);
                detR = trigFilterR.process (detR);
            }
            const float peak = std::max (std::abs (detL), std::abs (detR));
            env += (peak > env ? attAlpha : relAlpha) * (peak - env);
            const float excess = std::clamp ((env - threshLin) / std::max (0.01f, 1.0f - threshLin), 0.0f, 1.0f);
            targetGain = 1.0f - depth * excess;
            lastPhase = 1.0f - excess;
        }

        smoothedGain += smoothAlpha * (targetGain - smoothedGain);
        const float effGain = 1.0f - mix * (1.0f - smoothedGain);

        chL[i] = delL * effGain * outGain;
        if (chR) chR[i] = delR * effGain * outGain;
    }

    currentPhase.store (lastPhase, std::memory_order_relaxed);
    currentGain.store (smoothedGain, std::memory_order_relaxed);
}

void RareDuckProcessor::setCurrentProgram (int index)
{
    currentProgram = std::clamp (index, 0, getNumPrograms() - 1);
    auto setP = [this] (const char* id, float val) {
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (val));
    };
    if (currentProgram == 0) { setP ("mode", 0); setP ("curvePreset", 0); setP ("depth", 80); }
    else if (currentProgram == 1) { setP ("mode", 0); setP ("curvePreset", 1); setP ("depth", 55); }
    else if (currentProgram == 2) { setP ("mode", 0); setP ("curvePreset", 2); setP ("depth", 95); }
    else { setP ("mode", 2); setP ("depth", 70); setP ("trigFreq", 120); }
}

const juce::String RareDuckProcessor::getProgramName (int index)
{
    static const char* names[] = { "Classic 1/4 Pump", "Lo-Fi Pad Breathe", "Gate Chop", "Kick Detect Glue" };
    return names[std::clamp (index, 0, 3)];
}

void RareDuckProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("themeId", themeId.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void RareDuckProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (auto vt = juce::ValueTree::fromXml (*xml); vt.isValid())
        {
            themeId.store (static_cast<int> (vt.getProperty ("themeId", 0)));
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* RareDuckProcessor::createEditor() { return new RareDuckEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RareDuckProcessor(); }
