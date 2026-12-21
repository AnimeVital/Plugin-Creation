#include "PluginProcessor.h"
#include <ui/RareUiKit.h>

namespace
{
class RareWobbleEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RareWobbleEditor (RareWobbleProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p),
          header ("RM-09", "RARE WOBBLE", "rare-wobble", JucePlugin_VersionString, rare::ui::BrandPalette::accentWobble),
          kDrift (p.apvts, "drift", "DRIFT", this, rare::ui::BrandPalette::accentWobble),
          kWow (p.apvts, "wow", "WOW", this, rare::ui::BrandPalette::accentWobble),
          kFlutter (p.apvts, "flutter", "FLUTTER", this, rare::ui::BrandPalette::purple),
          kRate (p.apvts, "rate", "RATE", this, rare::ui::BrandPalette::accentWobble),
          kDepth (p.apvts, "depth", "DEPTH", this, rare::ui::BrandPalette::accentWobble),
          kRand (p.apvts, "randomness", "RANDOM", this, rare::ui::BrandPalette::purple),
          kSpread (p.apvts, "spread", "SPREAD", this, rare::ui::BrandPalette::purple),
          kMix (p.apvts, "mix", "MIX", this, rare::ui::BrandPalette::accentWobble),
          kOutput (p.apvts, "output", "OUTPUT", this, rare::ui::BrandPalette::cream)
    {
        setLookAndFeel (&lnf);
        lnf.setAccent (rare::ui::BrandPalette::accentWobble);
        lnf.setShell (header.getShell());

        header.onShellChanged = [this] (rare::ui::ShellStyle s) {
            lnf.setShell (s);
            applyShellToKnobs (s);
            repaint();
        };
        addAndMakeVisible (header);

        for (auto* k : getKnobs())
            addAndMakeVisible (*k);

        applyShellToKnobs (header.getShell());
        setSize (780, 460);
        startTimerHz (30);
    }

    ~RareWobbleEditor() override { stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        const auto accent = rare::ui::BrandPalette::accentWobble;
        rare::ui::RackGraphics::drawRackChassis (g, getLocalBounds(), header.getShell(), accent);

        auto oled = getLocalBounds().withTrimmedTop (58).removeFromTop (182).reduced (18, 4);
        rare::ui::RackGraphics::drawOledBezel (g, oled, accent, true);
        auto inner = oled.reduced (12, 8);

        const float rate = proc.apvts.getRawParameterValue ("rate")->load();
        const float depth = proc.apvts.getRawParameterValue ("depth")->load() * 0.01f;
        const float spread = proc.apvts.getRawParameterValue ("spread")->load() * 0.01f;
        const float waveW = static_cast<float> (inner.getWidth() - 82);

        g.setColour (accent.withAlpha (0.14f));
        g.drawHorizontalLine (inner.getCentreY(), static_cast<float> (inner.getX()), inner.getX() + waveW);

        // Animated LFO wave (Teal L + Purple R ghost separated by Stereo Spread)
        auto drawLfo = [&] (float phaseOffset, juce::Colour col, float strokeW) {
            juce::Path p;
            for (int i = 0; i <= 72; ++i)
            {
                const float t = static_cast<float> (i) / 72.0f;
                const float x = inner.getX() + t * waveW;
                const float amp = (inner.getHeight() * 0.36f) * (0.15f + 0.85f * depth);
                const float y = inner.getCentreY()
                                - std::sin (t * 10.0f + animPhase + phaseOffset) * amp
                                - std::sin (t * 23.0f + animPhase * 1.9f + phaseOffset) * amp * 0.2f;
                if (i == 0) p.startNewSubPath (x, y);
                else p.lineTo (x, y);
            }
            g.setColour (col);
            g.strokePath (p, juce::PathStrokeType (strokeW));
        };

        if (spread > 0.05f)
            drawLfo (spread * 2.2f, rare::ui::BrandPalette::purple.withAlpha (0.85f), 2.0f);
        drawLfo (0.0f, accent, 2.5f);

        // Bobbing pixel wobble sprite synced to modulation rate & depth
        const float bobY = std::sin (animPhase) * (14.0f * depth);
        static const char* kWobbleSprite[8] = {
            "..TTTT..",
            ".TTTTTT.",
            "TWTWTTWT",
            "TTTTTTTT",
            "TTYYYYTT",
            ".TTTTTT.",
            ".T.TT.T.",
            "T..TT..T"
        };
        rare::ui::RackGraphics::drawPixelSprite (
            g, static_cast<float> (inner.getRight() - 62), static_cast<float> (inner.getCentreY() - 20) + bobY, 5.5f,
            kWobbleSprite, 8, 8, [&] (char ch) -> juce::Colour {
                if (ch == 'T') return accent;
                if (ch == 'W') return rare::ui::BrandPalette::oledBg;
                if (ch == 'Y') return rare::ui::BrandPalette::yellow;
                return juce::Colours::transparentBlack;
            });

        g.setColour (accent);
        g.setFont (lnf.makeFont (10.5f, true));
        g.drawText ("RATE " + juce::String (rate, 2) + "x  |  DEPTH " + juce::String (static_cast<int> (depth * 100.0f)) + "%",
                    inner.getX() + 4, inner.getY() + 2, 240, 14, juce::Justification::centredLeft);
    }

    void resized() override
    {
        header.setBounds (getLocalBounds().removeFromTop (48));

        auto area = getLocalBounds().withTrimmedTop (252).withTrimmedBottom (16).reduced (16, 6);
        auto knobs = getKnobs();
        const int kw = area.getWidth() / 9;
        for (int i = 0; i < 9; ++i)
            knobs[static_cast<size_t> (i)]->setBounds (area.getX() + i * kw, area.getY(), kw - 2, 165);
    }

private:
    std::array<rare::ui::LabeledKnob*, 9> getKnobs()
    {
        return { &kDrift, &kWow, &kFlutter, &kRate, &kDepth, &kRand, &kSpread, &kMix, &kOutput };
    }

    void applyShellToKnobs (rare::ui::ShellStyle s)
    {
        for (auto* k : getKnobs())
            k->applyShell (s);
    }

    void timerCallback() override
    {
        const float rate = proc.apvts.getRawParameterValue ("rate")->load();
        animPhase += 0.08f * rate;
        repaint();
    }

    RareWobbleProcessor& proc;
    rare::ui::RareLookAndFeel lnf;
    rare::ui::RackHeaderBar header;
    rare::ui::LabeledKnob kDrift, kWow, kFlutter, kRate, kDepth, kRand, kSpread, kMix, kOutput;
    float animPhase = 0.0f;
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
