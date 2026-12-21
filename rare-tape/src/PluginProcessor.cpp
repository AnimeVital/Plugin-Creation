#include "PluginProcessor.h"
#include <ui/RareUiKit.h>

namespace
{
class RareTapeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RareTapeEditor (RareTapeProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p),
          header ("RM-03", "RARE TAPE", "rare-tape", JucePlugin_VersionString, rare::ui::BrandPalette::accentTape),
          autoGainBtn ("Auto Gain", this, p.apvts.getParameter ("autoGain")),
          kDrive (p.apvts, "drive", "DRIVE", this, rare::ui::BrandPalette::accentTape),
          kBias (p.apvts, "bias", "BIAS", this, rare::ui::BrandPalette::purple),
          kBump (p.apvts, "headBump", "HEAD BUMP", this, rare::ui::BrandPalette::accentTape),
          kHighs (p.apvts, "highs", "HIGHS", this, rare::ui::BrandPalette::purple),
          kWow (p.apvts, "wow", "WOW & FLUT", this, rare::ui::BrandPalette::accentTape),
          kMix (p.apvts, "mix", "MIX", this, rare::ui::BrandPalette::purple),
          kOutput (p.apvts, "output", "OUTPUT", this, rare::ui::BrandPalette::cream)
    {
        setLookAndFeel (&lnf);
        lnf.setAccent (rare::ui::BrandPalette::accentTape);
        lnf.setShell (header.getShell());

        header.onShellChanged = [this] (rare::ui::ShellStyle s) {
            lnf.setShell (s);
            applyShellToKnobs (s);
            repaint();
        };
        addAndMakeVisible (header);

        machineBox.addItemList ({ "Studio 15", "Studio 30", "Cassette", "Worn" }, 1);
        addAndMakeVisible (machineBox);
        machineAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "machine", machineBox);

        speedBox.addItemList ({ "7.5 ips", "15 ips", "30 ips" }, 1);
        addAndMakeVisible (speedBox);
        speedAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "speed", speedBox);

        osBox.addItemList ({ "OS: Off", "OS: 2x", "OS: 4x" }, 1);
        addAndMakeVisible (osBox);
        osAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "oversampling", osBox);

        autoGainBtn.setClickingTogglesState (true);
        addAndMakeVisible (autoGainBtn);
        autoGainAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "autoGain", autoGainBtn);

        for (auto* k : getKnobs())
            addAndMakeVisible (*k);

        applyShellToKnobs (header.getShell());
        setSize (780, 470);
        startTimerHz (30);
    }

    ~RareTapeEditor() override { stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        const auto accent = rare::ui::BrandPalette::accentTape;
        rare::ui::RackGraphics::drawRackChassis (g, getLocalBounds(), header.getShell(), accent);

        auto deck = getLocalBounds().withTrimmedTop (96).removeFromTop (168).reduced (18, 4);
        rare::ui::RackGraphics::drawOledBezel (g, deck, accent, true);
        auto inner = deck.reduced (12, 8);

        // Dual spinning cassette reels
        auto drawReel = [&] (float cx, float cy) {
            g.setColour (juce::Colour (0xFF1C1916));
            g.fillEllipse (cx - 42.0f, cy - 42.0f, 84.0f, 84.0f);
            g.setColour (rare::ui::BrandPalette::cream);
            g.drawEllipse (cx - 42.0f, cy - 42.0f, 84.0f, 84.0f, 1.8f);
            g.setColour (accent.withAlpha (0.45f));
            g.drawEllipse (cx - 26.0f, cy - 26.0f, 52.0f, 52.0f, 1.2f);
            for (int i = 0; i < 3; ++i)
            {
                const float a = reelAngle + static_cast<float> (i) * juce::MathConstants<float>::twoPi / 3.0f;
                g.setColour (accent);
                g.drawLine (cx + std::cos (a) * 10.0f, cy + std::sin (a) * 10.0f,
                            cx + std::cos (a) * 36.0f, cy + std::sin (a) * 36.0f, 2.6f);
            }
            g.setColour (rare::ui::BrandPalette::oledBg);
            g.fillEllipse (cx - 9.0f, cy - 9.0f, 18.0f, 18.0f);
        };
        const float reelY = inner.getY() + 54.0f;
        const float leftX = inner.getX() + 92.0f;
        const float rightX = inner.getRight() - 92.0f;
        drawReel (leftX, reelY);
        drawReel (rightX, reelY);

        // Live flutter waveform trace in center window between reels
        const float waveX1 = leftX + 56.0f;
        const float waveX2 = rightX - 56.0f;
        const float wow = proc.apvts.getRawParameterValue ("wow")->load() * 0.01f;
        const float heat = std::clamp (proc.heatLevel.load (std::memory_order_relaxed), 0.0f, 1.0f);

        juce::Path wave;
        for (int i = 0; i <= 48; ++i)
        {
            const float t = static_cast<float> (i) / 48.0f;
            const float x = waveX1 + t * (waveX2 - waveX1);
            const float env = std::sin (t * juce::MathConstants<float>::pi);
            const float y = reelY + env * (6.0f + wow * 18.0f + heat * 12.0f)
                            * std::sin (t * 14.0f + reelAngle * 2.5f);
            if (i == 0) wave.startNewSubPath (x, y);
            else wave.lineTo (x, y);
        }
        g.setColour (accent);
        g.strokePath (wave, juce::PathStrokeType (2.0f));

        // Segmented LED VU / Heat bar
        auto vu = inner.removeFromBottom (24).reduced (10, 3);
        const int segs = 28;
        const float sw = static_cast<float> (vu.getWidth() - 48) / segs;
        g.setColour (rare::ui::BrandPalette::cream.withAlpha (0.8f));
        g.setFont (lnf.makeFont (10.5f, true));
        g.drawText ("VU/HEAT", vu.getX(), vu.getY(), 46, vu.getHeight(), juce::Justification::centredLeft);

        for (int i = 0; i < segs; ++i)
        {
            const float frac = static_cast<float> (i) / segs;
            const bool lit = frac < heat;
            juce::Colour col = frac > 0.82f ? rare::ui::BrandPalette::accentStop
                             : frac > 0.62f ? accent
                                            : rare::ui::BrandPalette::accentDuck;
            g.setColour (lit ? col : juce::Colour (0xFF221E1A));
            g.fillRect (vu.getX() + 48.0f + i * sw + 1.5f, static_cast<float> (vu.getY() + 2), sw - 3.0f, static_cast<float> (vu.getHeight() - 4));
        }
    }

    void resized() override
    {
        header.setBounds (getLocalBounds().removeFromTop (48));

        auto bar = getLocalBounds().withTrimmedTop (54).removeFromTop (36).reduced (18, 4);
        machineBox.setBounds (bar.removeFromLeft (150));
        bar.removeFromLeft (8);
        speedBox.setBounds (bar.removeFromLeft (110));
        bar.removeFromLeft (8);
        osBox.setBounds (bar.removeFromLeft (105));
        bar.removeFromLeft (8);
        autoGainBtn.setBounds (bar.removeFromLeft (110));

        auto knobsArea = getLocalBounds().withTrimmedTop (272).withTrimmedBottom (16).reduced (18, 6);
        auto knobs = getKnobs();
        const int kw = knobsArea.getWidth() / 7;
        for (int i = 0; i < 7; ++i)
            knobs[static_cast<size_t> (i)]->setBounds (knobsArea.getX() + i * kw, knobsArea.getY(), kw - 4, 155);
    }

private:
    std::array<rare::ui::LabeledKnob*, 7> getKnobs()
    {
        return { &kDrive, &kBias, &kBump, &kHighs, &kWow, &kMix, &kOutput };
    }

    void applyShellToKnobs (rare::ui::ShellStyle s)
    {
        for (auto* k : getKnobs())
            k->applyShell (s);
    }

    void timerCallback() override
    {
        reelAngle += 0.055f + proc.heatLevel.load (std::memory_order_relaxed) * 0.09f;
        if (reelAngle > juce::MathConstants<float>::twoPi) reelAngle -= juce::MathConstants<float>::twoPi;
        repaint();
    }

    RareTapeProcessor& proc;
    rare::ui::RareLookAndFeel lnf;
    rare::ui::RackHeaderBar header;
    juce::ComboBox machineBox, speedBox, osBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> machineAtt, speedAtt, osAtt;
    rare::ui::AutomatableButton autoGainBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt;
    rare::ui::LabeledKnob kDrive, kBias, kBump, kHighs, kWow, kMix, kOutput;
    float reelAngle = 0.0f;
};
} // namespace

RareTapeProcessor::RareTapeProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout RareTapeProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "machine", 1 }, "Machine",
                                                               juce::StringArray { "Studio 15", "Studio 30", "Cassette", "Worn" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "speed", 1 }, "Tape Speed",
                                                               juce::StringArray { "7.5 ips", "15 ips", "30 ips" }, 1));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "drive", 1 }, "Drive",
                                                              juce::NormalisableRange<float> (-12.0f, 24.0f, 0.1f), 6.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "bias", 1 }, "Bias",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "headBump", 1 }, "Head Bump",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highs", 1 }, "Highs",
                                                              juce::NormalisableRange<float> (-12.0f, 6.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "wow", 1 }, "Wow & Flutter",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 12.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output",
                                                              juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "autoGain", 1 }, "Auto Gain", true));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "oversampling", 1 }, "Oversampling",
                                                               juce::StringArray { "Off", "2x", "4x" }, 1));
    return { p.begin(), p.end() };
}

void RareTapeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = std::max (8000.0, sampleRate);
    modDelay.prepare (sr, 2, 60.0);
    dcL.prepare (sr, 12.0);
    dcR.prepare (sr, 12.0);
    adaaPrevXL = adaaPrevFL = adaaPrevXR = adaaPrevFR = 0.0f;
    os2x = std::make_unique<juce::dsp::Oversampling<float>> (2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    os4x = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    os2x->initProcessing (static_cast<size_t> (std::max (1, samplesPerBlock)));
    os4x->initProcessing (static_cast<size_t> (std::max (1, samplesPerBlock)));
}

bool RareTapeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && layouts.getMainInputChannelSet() == out;
}

float RareTapeProcessor::saturateADAA (float x, float bias, float& prevX, float& prevF) const noexcept
{
    const float xb = x + bias * 0.28f;
    // Antiderivative of tanh(u) is log(cosh(u))
    const auto F = [] (float u) noexcept -> float {
        const float au = std::abs (u);
        return au + std::log (0.5f * (1.0f + std::exp (-2.0f * au)));
    };
    const float curF = F (xb);
    float y = 0.0f;
    const float dx = xb - prevX;
    if (std::abs (dx) > 1e-4f)
        y = (curF - prevF) / dx;
    else
        y = std::tanh (0.5f * (xb + prevX));
    prevX = xb;
    prevF = curF;
    return y;
}

void RareTapeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    if (numCh == 0 || numSamples == 0) return;

    const int machine = static_cast<int> (apvts.getRawParameterValue ("machine")->load());
    const int speed = static_cast<int> (apvts.getRawParameterValue ("speed")->load());
    const float driveDb = apvts.getRawParameterValue ("drive")->load();
    const float bias = apvts.getRawParameterValue ("bias")->load() * 0.01f;
    const float bump = apvts.getRawParameterValue ("headBump")->load() * 0.01f;
    const float highsDb = apvts.getRawParameterValue ("highs")->load();
    const float wow = apvts.getRawParameterValue ("wow")->load() * 0.01f;
    const float mix = apvts.getRawParameterValue ("mix")->load() * 0.01f;
    const float outDb = apvts.getRawParameterValue ("output")->load();
    const bool autoGain = apvts.getRawParameterValue ("autoGain")->load() > 0.5f;
    const int osMode = static_cast<int> (apvts.getRawParameterValue ("oversampling")->load());

    setLatencySamples (osMode == 2 ? static_cast<int> (std::round (os4x->getLatencyInSamples()))
                     : osMode == 1 ? static_cast<int> (std::round (os2x->getLatencyInSamples()))
                                   : 0);

    // Machine-specific tonal & saturation shaping
    const double bumpFreq = (speed == 0) ? 62.0 : (speed == 1 ? 95.0 : 145.0);
    const double machineHighsOffset = (machine == 0) ? 0.0 : (machine == 1 ? -1.5 : (machine == 2 ? -4.5 : -7.0));
    const float machineDriveScale = (machine == 0) ? 1.0f : (machine == 1 ? 1.25f : (machine == 2 ? 1.55f : 1.85f));

    preEmphL.setCoefficients (rare::dsp::DoubleBiquad::Type::HighShelf, sr, 3200.0, 0.707, 4.5);
    preEmphR.setCoefficients (rare::dsp::DoubleBiquad::Type::HighShelf, sr, 3200.0, 0.707, 4.5);
    deEmphL.setCoefficients (rare::dsp::DoubleBiquad::Type::HighShelf, sr, 3200.0, 0.707, -4.5);
    deEmphR.setCoefficients (rare::dsp::DoubleBiquad::Type::HighShelf, sr, 3200.0, 0.707, -4.5);
    headBumpL.setCoefficients (rare::dsp::DoubleBiquad::Type::Bell, sr, bumpFreq, 1.2, bump * 4.5);
    headBumpR.setCoefficients (rare::dsp::DoubleBiquad::Type::Bell, sr, bumpFreq, 1.2, bump * 4.5);
    highsL.setCoefficients (rare::dsp::DoubleBiquad::Type::HighShelf, sr, 6500.0, 0.707, highsDb + machineHighsOffset);
    highsR.setCoefficients (rare::dsp::DoubleBiquad::Type::HighShelf, sr, 6500.0, 0.707, highsDb + machineHighsOffset);

    const float driveGain = juce::Decibels::decibelsToGain (driveDb) * machineDriveScale;
    const float compGain = autoGain ? (1.0f / std::max (1.0f, std::pow (driveGain, 0.65f))) : 1.0f;
    const float outGain = juce::Decibels::decibelsToGain (outDb) * compGain;

    rare::dsp::ModulatedDelay::Params mp;
    mp.wow = wow * (machine >= 2 ? 0.9f : 0.45f);
    mp.flutter = wow * (machine >= 2 ? 0.55f : 0.25f);
    mp.depth = 1.0f;

    auto* chL = buffer.getWritePointer (0);
    auto* chR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    float peakHeat = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float dryL = chL[i];
        const float dryR = chR ? chR[i] : dryL;

        float wL = preEmphL.process (dryL) * driveGain;
        float wR = preEmphR.process (dryR) * driveGain;
        peakHeat = std::max (peakHeat, std::max (std::abs (wL), std::abs (wR)));

        wL = dcL.process (saturateADAA (wL, bias, adaaPrevXL, adaaPrevFL));
        wR = dcR.process (saturateADAA (wR, bias, adaaPrevXR, adaaPrevFR));

        wL = highsL.process (headBumpL.process (deEmphL.process (wL)));
        wR = highsR.process (headBumpR.process (deEmphR.process (wR)));

        modDelay.processFrame (wL, wR, mp);

        chL[i] = (dryL * (1.0f - mix) + wL * mix) * outGain;
        if (chR) chR[i] = (dryR * (1.0f - mix) + wR * mix) * outGain;
    }

    heatLevel.store (std::clamp (peakHeat * 0.45f, 0.0f, 1.0f), std::memory_order_relaxed);
}

void RareTapeProcessor::setCurrentProgram (int index)
{
    currentProgram = std::clamp (index, 0, getNumPrograms() - 1);
    auto setP = [this] (const char* id, float val) {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (val));
    };
    if (currentProgram == 0) { setP ("machine", 0); setP ("drive", 4.0f); setP ("headBump", 25.0f); setP ("wow", 5.0f); }
    else if (currentProgram == 1) { setP ("machine", 1); setP ("drive", 10.0f); setP ("headBump", 55.0f); setP ("wow", 10.0f); }
    else if (currentProgram == 2) { setP ("machine", 2); setP ("drive", 14.0f); setP ("headBump", 40.0f); setP ("wow", 45.0f); }
    else { setP ("machine", 3); setP ("drive", 18.0f); setP ("headBump", 60.0f); setP ("wow", 65.0f); }
}

const juce::String RareTapeProcessor::getProgramName (int index)
{
    static const char* names[] = { "Master Glue", "Drum Bus Punch", "Lo-Fi Cassette", "Worn Tape" };
    return names[std::clamp (index, 0, 3)];
}

void RareTapeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("themeId", themeId.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void RareTapeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (auto vt = juce::ValueTree::fromXml (*xml); vt.isValid())
        {
            themeId.store (static_cast<int> (vt.getProperty ("themeId", 0)));
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* RareTapeProcessor::createEditor() { return new RareTapeEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RareTapeProcessor(); }
