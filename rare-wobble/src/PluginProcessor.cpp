#include "PluginProcessor.h"
#include <ui/RareUiKit.h>
#include <ui/RareUpdateChecker.h>

namespace
{
class RareWobbleEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RareWobbleEditor (RareWobbleProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p),
          kDrift (p.apvts, "drift", "DRIFT", this),
          kWow (p.apvts, "wow", "WOW", this),
          kFlutter (p.apvts, "flutter", "FLUTTER", this, true),
          kRate (p.apvts, "rate", "RATE", this),
          kDepth (p.apvts, "depth", "DEPTH", this),
          kRand (p.apvts, "randomness", "RANDOM", this, true),
          kSpread (p.apvts, "spread", "SPREAD", this, true),
          kMix (p.apvts, "mix", "MIX", this),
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

        for (auto* k : { &kDrift, &kWow, &kFlutter, &kRate, &kDepth, &kRand, &kSpread, &kMix, &kOutput })
            addAndMakeVisible (*k);

        setSize (760, 440);
        startTimerHz (30);
    }

    ~RareWobbleEditor() override { stopTimer(); setLookAndFeel (nullptr); }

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
        g.drawText ("RARE WOBBLE", 76, 10, 220, 24, juce::Justification::centredLeft);

        auto area = getLocalBounds().withTrimmedTop (56).removeFromTop (170).reduced (16, 4);
        g.setColour (rare::ui::BrandPalette::ink);
        if (is8) { g.fillRect (area); g.setColour (rare::ui::BrandPalette::cream); g.drawRect (area, 2); }
        else { g.fillRoundedRectangle (area.toFloat(), 8.0f); g.setColour (rare::ui::BrandPalette::border); g.drawRoundedRectangle (area.toFloat(), 8.0f, 1.0f); }

        auto drawTrace = [&] (const std::array<std::atomic<float>, 64>& arr, juce::Colour col) {
            juce::Path p;
            const float dx = static_cast<float> (area.getWidth() - 12) / 63.0f;
            for (int i = 0; i < 64; ++i)
            {
                const float v = std::clamp (arr[static_cast<size_t> (i)].load (std::memory_order_relaxed) / 10.0f, -1.0f, 1.0f);
                const float x = area.getX() + 6.0f + i * dx;
                const float y = area.getCentreY() - v * (area.getHeight() * 0.4f);
                if (i == 0) p.startNewSubPath (x, y);
                else p.lineTo (x, y);
                if (is8)
                {
                    g.setColour (col);
                    g.fillRect (x - 2.0f, y - 2.0f, 5.0f, 5.0f);
                }
            }
            g.setColour (col);
            g.strokePath (p, juce::PathStrokeType (is8 ? 2.5f : 2.0f));
        };

        drawTrace (proc.traceR, rare::ui::BrandPalette::purple);
        drawTrace (proc.traceL, rare::ui::BrandPalette::cream);
    }

    void resized() override
    {
        auto top = getLocalBounds().removeFromTop (44);
        themeBtn.setBounds (top.removeFromRight (96).reduced (8, 8));
        updateControl.setBounds (top.removeFromRight (176).reduced (4, 8));

        auto area = getLocalBounds().withTrimmedTop (240).reduced (14, 6);
        rare::ui::LabeledKnob* knobs[] = { &kDrift, &kWow, &kFlutter, &kRate, &kDepth, &kRand, &kSpread, &kMix, &kOutput };
        const int kw = area.getWidth() / 9;
        for (int i = 0; i < 9; ++i)
            knobs[i]->setBounds (area.getX() + i * kw, area.getY(), kw - 2, 165);
    }

private:
    void timerCallback() override { repaint(); }

    RareWobbleProcessor& proc;
    rare::ui::RareLookAndFeel lnf;
    rare::ui::UpdateControl updateControl { "rare-wobble", JucePlugin_VersionString };
    juce::TextButton themeBtn;
    rare::ui::LabeledKnob kDrift, kWow, kFlutter, kRate, kDepth, kRand, kSpread, kMix, kOutput;
};
} // namespace

RareWobbleProcessor::RareWobbleProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout RareWobbleProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto pct = [] (const char* id, const char* name, float def) {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
                                                            juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), def);
    };
    p.push_back (pct ("drift", "Drift", 40.0f));
    p.push_back (pct ("wow", "Wow", 35.0f));
    p.push_back (pct ("flutter", "Flutter", 15.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "rate", 1 }, "Wobble Rate",
                                                              juce::NormalisableRange<float> (0.25f, 4.0f, 0.01f), 1.0f));
    p.push_back (pct ("depth", "Depth", 50.0f));
    p.push_back (pct ("randomness", "Randomness", 45.0f));
    p.push_back (pct ("spread", "Stereo Spread", 55.0f));
    p.push_back (pct ("mix", "Mix", 100.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output",
                                                              juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    return { p.begin(), p.end() };
}

void RareWobbleProcessor::prepareToPlay (double sampleRate, int)
{
    sr = std::max (8000.0, sampleRate);
    modDelay.prepare (sr, 2, 60.0);
    modDelay.reset (0x574F42424C4501ULL);
}

bool RareWobbleProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && layouts.getMainInputChannelSet() == out;
}

void RareWobbleProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    if (numCh == 0 || numSamples == 0) return;

    const float depth = apvts.getRawParameterValue ("depth")->load() * 0.01f;
    const float mix = apvts.getRawParameterValue ("mix")->load() * 0.01f;
    const float outDb = apvts.getRawParameterValue ("output")->load();
    if ((depth < 1e-5f || mix < 1e-5f) && std::abs (outDb) < 1e-4f)
        return;

    rare::dsp::ModulatedDelay::Params mp;
    mp.drift = apvts.getRawParameterValue ("drift")->load() * 0.01f;
    mp.wow = apvts.getRawParameterValue ("wow")->load() * 0.01f;
    mp.flutter = apvts.getRawParameterValue ("flutter")->load() * 0.01f;
    mp.rateScale = apvts.getRawParameterValue ("rate")->load();
    mp.depth = depth;
    mp.randomness = apvts.getRawParameterValue ("randomness")->load() * 0.01f;
    mp.stereoSpread = apvts.getRawParameterValue ("spread")->load() * 0.01f;

    const float outGain = juce::Decibels::decibelsToGain (outDb);
    auto* chL = buffer.getWritePointer (0);
    auto* chR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    float mL = 0.0f, mR = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float dryL = chL[i];
        const float dryR = chR ? chR[i] : dryL;
        float wL = dryL, wR = dryR;
        modDelay.processFrame (wL, wR, mp, &mL, &mR);

        chL[i] = (dryL * (1.0f - mix) + wL * mix) * outGain;
        if (chR) chR[i] = (dryR * (1.0f - mix) + wR * mix) * outGain;
    }

    const size_t idx = static_cast<size_t> (traceWrite++ & 63);
    traceL[idx].store (mL, std::memory_order_relaxed);
    traceR[idx].store (mR, std::memory_order_relaxed);
}

void RareWobbleProcessor::setCurrentProgram (int index)
{
    currentProgram = std::clamp (index, 0, getNumPrograms() - 1);
    auto setP = [this] (const char* id, float val) {
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (val));
    };
    if (currentProgram == 0) { setP ("drift", 35); setP ("wow", 25); setP ("flutter", 8); setP ("depth", 35); setP ("spread", 40); }
    else if (currentProgram == 1) { setP ("drift", 65); setP ("wow", 55); setP ("flutter", 22); setP ("depth", 65); setP ("spread", 75); }
    else if (currentProgram == 2) { setP ("drift", 80); setP ("wow", 85); setP ("flutter", 45); setP ("depth", 95); setP ("spread", 90); }
    else { setP ("drift", 25); setP ("wow", 40); setP ("flutter", 20); setP ("depth", 45); setP ("mix", 50); setP ("spread", 100); }
}

const juce::String RareWobbleProcessor::getProgramName (int index)
{
    static const char* names[] = { "Warm Rhodes Drift", "Dusty Tape Keys", "Seasick Lo-Fi", "Wide Stereo Detune" };
    return names[std::clamp (index, 0, 3)];
}

void RareWobbleProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("themeId", themeId.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void RareWobbleProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (auto vt = juce::ValueTree::fromXml (*xml); vt.isValid())
        {
            themeId.store (static_cast<int> (vt.getProperty ("themeId", 0)));
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* RareWobbleProcessor::createEditor() { return new RareWobbleEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RareWobbleProcessor(); }
