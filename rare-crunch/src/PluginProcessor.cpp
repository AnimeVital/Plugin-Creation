#include "PluginProcessor.h"
#include <ui/RareUiKit.h>

namespace
{
class RareCrunchEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RareCrunchEditor (RareCrunchProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p),
          header ("RM-04", "RARE CRUNCH", "rare-crunch", JucePlugin_VersionString, rare::ui::BrandPalette::accentCrunch),
          kBits (p.apvts, "bits", "BITS", this, rare::ui::BrandPalette::accentCrunch),
          kRate (p.apvts, "rate", "RATE Hz", this, rare::ui::BrandPalette::accentCrunch),
          kDither (p.apvts, "dither", "DITHER", this, rare::ui::BrandPalette::purple),
          kJitter (p.apvts, "jitter", "JITTER", this, rare::ui::BrandPalette::purple),
          kPre (p.apvts, "preFilter", "PRE LP", this, rare::ui::BrandPalette::accentCrunch),
          kPost (p.apvts, "postFilter", "POST LP", this, rare::ui::BrandPalette::purple),
          kDrive (p.apvts, "drive", "DRIVE", this, rare::ui::BrandPalette::accentCrunch),
          kMix (p.apvts, "mix", "MIX", this, rare::ui::BrandPalette::purple),
          kOutput (p.apvts, "output", "OUTPUT", this, rare::ui::BrandPalette::cream)
    {
        setLookAndFeel (&lnf);
        lnf.setAccent (rare::ui::BrandPalette::accentCrunch);
        lnf.setShell (header.getShell());

        header.onShellChanged = [this] (rare::ui::ShellStyle s) {
            lnf.setShell (s);
            applyShellToKnobs (s);
            repaint();
        };
        addAndMakeVisible (header);

        convBox.addItemList ({ "Clean", "Old Sampler", "Console" }, 1);
        addAndMakeVisible (convBox);
        convAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "converter", convBox);

        for (auto* k : getKnobs())
            addAndMakeVisible (*k);

        applyShellToKnobs (header.getShell());
        setSize (780, 465);
        startTimerHz (30);
    }

    ~RareCrunchEditor() override { stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        const auto accent = rare::ui::BrandPalette::accentCrunch;
        rare::ui::RackGraphics::drawRackChassis (g, getLocalBounds(), header.getShell(), accent);

        auto scope = getLocalBounds().withTrimmedTop (94).removeFromTop (162).reduced (18, 4);
        rare::ui::RackGraphics::drawOledBezel (g, scope, accent, true);
        auto inner = scope.reduced (10, 8);

        // Retro 8-bit pixel grid inside OLED
        g.setColour (accent.withAlpha (0.12f));
        g.drawHorizontalLine (inner.getCentreY(), static_cast<float> (inner.getX()), static_cast<float> (inner.getRight()));
        for (int i = 1; i < 8; ++i)
            g.drawVerticalLine (inner.getX() + (inner.getWidth() * i) / 8, static_cast<float> (inner.getY()), static_cast<float> (inner.getBottom()));

        // Staircase bit-crushing oscilloscope
        const float bits = proc.apvts.getRawParameterValue ("bits")->load();
        const float rate = proc.apvts.getRawParameterValue ("rate")->load();
        const float waveW = static_cast<float> (inner.getWidth() - 74);
        const float midY = inner.getCentreY() * 1.0f;
        const float ampY = inner.getHeight() * 0.42f;
        const int stride = std::max (2, static_cast<int> (std::round (48000.0f / std::max (2000.0f, rate))));
        const float dx = waveW / 128.0f;

        for (int i = 0; i < 128; i += stride)
        {
            const float v = std::clamp (proc.scopeSamples[static_cast<size_t> (i)].load (std::memory_order_relaxed), -1.0f, 1.0f);
            const float y = midY - v * ampY;
            const float bw = std::max (3.0f, dx * static_cast<float> (stride) - 1.0f);
            g.setColour (accent.withAlpha (0.28f));
            g.fillRect (inner.getX() + i * dx, std::min (midY, y), bw, std::abs (y - midY));
            g.setColour (accent);
            g.fillRect (inner.getX() + i * dx, y - 2.0f, bw, 4.0f);
        }

        // Pixel chomp sprite reacting to bit depth (chomps wider as Bits drops)
        const float crunchAmt = std::clamp ((16.0f - bits) / 15.0f, 0.0f, 1.0f);
        const bool mouthOpen = (crunchAmt > 0.15f) && (std::sin (animPhase * (1.0f + crunchAmt * 2.5f)) > -0.15f);
        static const char* kChompOpen[8] = {
            "..GGGG..",
            ".GGGGGG.",
            "GGEGG...",
            "GGGG....",
            "GGGG....",
            "GGGGG...",
            ".GGGGGG.",
            "..GGGG.."
        };
        static const char* kChompClosed[8] = {
            "..GGGG..",
            ".GGGGGG.",
            "GGEGGGGG",
            "GGGGGGGG",
            "GGGGGGGG",
            "GGGGGGGG",
            ".GGGGGG.",
            "..GGGG.."
        };
        rare::ui::RackGraphics::drawPixelSprite (
            g, static_cast<float> (inner.getRight() - 56), static_cast<float> (inner.getCentreY() - 22), 5.5f,
            mouthOpen ? kChompOpen : kChompClosed, 8, 8, [&] (char ch) -> juce::Colour {
                if (ch == 'G') return accent;
                if (ch == 'E') return rare::ui::BrandPalette::oledBg;
                return juce::Colours::transparentBlack;
            });

        g.setColour (accent);
        g.setFont (lnf.makeFont (10.5f, true));
        g.drawText (juce::String (bits, 1) + " BIT  |  " + juce::String (static_cast<int> (rate)) + " Hz",
                    inner.getX() + 4, inner.getY() + 2, 220, 14, juce::Justification::centredLeft);
    }

    void resized() override
    {
        header.setBounds (getLocalBounds().removeFromTop (48));
        convBox.setBounds (getLocalBounds().withTrimmedTop (54).removeFromTop (34).reduced (18, 4).removeFromLeft (180));

        auto area = getLocalBounds().withTrimmedTop (266).withTrimmedBottom (16).reduced (16, 6);
        auto knobs = getKnobs();
        const int kw = area.getWidth() / 9;
        for (int i = 0; i < 9; ++i)
            knobs[static_cast<size_t> (i)]->setBounds (area.getX() + i * kw, area.getY(), kw - 2, 165);
    }

private:
    std::array<rare::ui::LabeledKnob*, 9> getKnobs()
    {
        return { &kBits, &kRate, &kDither, &kJitter, &kPre, &kPost, &kDrive, &kMix, &kOutput };
    }

    void applyShellToKnobs (rare::ui::ShellStyle s)
    {
        for (auto* k : getKnobs())
            k->applyShell (s);
    }

    void timerCallback() override { animPhase += 0.14f; repaint(); }

    RareCrunchProcessor& proc;
    rare::ui::RareLookAndFeel lnf;
    rare::ui::RackHeaderBar header;
    juce::ComboBox convBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> convAtt;
    rare::ui::LabeledKnob kBits, kRate, kDither, kJitter, kPre, kPost, kDrive, kMix, kOutput;
    float animPhase = 0.0f;
};
} // namespace

RareCrunchProcessor::RareCrunchProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout RareCrunchProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "bits", 1 }, "Bits",
                                                              juce::NormalisableRange<float> (1.0f, 16.0f, 0.1f), 16.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "rate", 1 }, "Sample Rate",
                                                              juce::NormalisableRange<float> (500.0f, 48000.0f, 1.0f, 0.35f), 48000.0f));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "converter", 1 }, "Converter",
                                                               juce::StringArray { "Clean", "Old Sampler", "Console" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "dither", 1 }, "Dither",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "jitter", 1 }, "Jitter",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "preFilter", 1 }, "Pre Filter",
                                                              juce::NormalisableRange<float> (200.0f, 20000.0f, 1.0f, 0.35f), 20000.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "postFilter", 1 }, "Post Filter",
                                                              juce::NormalisableRange<float> (200.0f, 20000.0f, 1.0f, 0.35f), 20000.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "drive", 1 }, "Drive",
                                                              juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output",
                                                              juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    return { p.begin(), p.end() };
}

void RareCrunchProcessor::prepareToPlay (double sampleRate, int)
{
    sr = std::max (8000.0, sampleRate);
    rng.reset (0xC0FFEE123456789ULL);
    preFilterL.reset(); preFilterR.reset();
    postFilterL.reset(); postFilterR.reset();
    holdL = holdR = 0.0f;
    holdPhase = 0.0;
}

bool RareCrunchProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && layouts.getMainInputChannelSet() == out;
}

void RareCrunchProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    if (numCh == 0 || numSamples == 0) return;

    const float bits = apvts.getRawParameterValue ("bits")->load();
    const float targetRate = apvts.getRawParameterValue ("rate")->load();
    const int conv = static_cast<int> (apvts.getRawParameterValue ("converter")->load());
    const float dither = apvts.getRawParameterValue ("dither")->load() * 0.01f;
    const float jitter = apvts.getRawParameterValue ("jitter")->load() * 0.01f;
    const float preHz = apvts.getRawParameterValue ("preFilter")->load();
    const float postHz = apvts.getRawParameterValue ("postFilter")->load();
    const float driveDb = apvts.getRawParameterValue ("drive")->load();
    const float mix = apvts.getRawParameterValue ("mix")->load() * 0.01f;
    const float outDb = apvts.getRawParameterValue ("output")->load();

    // Bit-identical pass-through at default settings
    if (conv == 0 && bits >= 15.99f && targetRate >= 47999.0f && preHz >= 19999.0f &&
        postHz >= 19999.0f && driveDb < 0.01f && std::abs (outDb) < 0.01f)
    {
        const auto* rL = buffer.getReadPointer (0);
        for (int i = 0; i < numSamples; i += 4)
            scopeSamples[static_cast<size_t> (scopeWriteIdx++ & 127)].store (rL[i], std::memory_order_relaxed);
        return;
    }

    const bool usePre = preHz < 19900.0f || conv == 1;
    const bool usePost = postHz < 19900.0f || conv == 1;
    const double effPre = (conv == 1) ? std::min (static_cast<double> (preHz), 11500.0) : static_cast<double> (preHz);
    const double effPost = (conv == 1) ? std::min (static_cast<double> (postHz), 12000.0) : static_cast<double> (postHz);
    if (usePre) { preFilterL.setCoefficients (rare::dsp::DoubleBiquad::Type::LowPass, sr, effPre, 0.707); preFilterR.setCoefficients (rare::dsp::DoubleBiquad::Type::LowPass, sr, effPre, 0.707); }
    if (usePost) { postFilterL.setCoefficients (rare::dsp::DoubleBiquad::Type::LowPass, sr, effPost, 0.75); postFilterR.setCoefficients (rare::dsp::DoubleBiquad::Type::LowPass, sr, effPost, 0.75); }

    const float driveGain = juce::Decibels::decibelsToGain (driveDb);
    const float outGain = juce::Decibels::decibelsToGain (outDb);
    const float steps = std::pow (2.0f, bits - 1.0f);
    const float invSteps = 1.0f / steps;
    const double baseInc = std::clamp (static_cast<double> (targetRate) / sr, 0.005, 1.0);

    auto quantize = [&] (float x) noexcept -> float {
        float v = x;
        if (conv == 1) // Old Sampler mu-law compander
        {
            constexpr float mu = 16.0f;
            const float av = std::clamp (std::abs (v), 0.0f, 1.0f);
            v = std::copysign (std::log (1.0f + mu * av) / std::log (1.0f + mu), v);
        }
        v += dither * rng.nextTpdf() * invSteps;
        if (conv == 2) // Console mid-tread harsher quantize
            v = std::floor (v * steps + 0.5f) * invSteps;
        else
            v = std::round (v * steps) * invSteps;

        if (conv == 1)
        {
            constexpr float mu = 16.0f;
            const float av = std::clamp (std::abs (v), 0.0f, 1.0f);
            v = std::copysign ((std::pow (1.0f + mu, av) - 1.0f) / mu, v);
        }
        return std::clamp (v, -1.0f, 1.0f);
    };

    auto* chL = buffer.getWritePointer (0);
    auto* chR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float dryL = chL[i];
        const float dryR = chR ? chR[i] : dryL;

        float wL = usePre ? preFilterL.process (dryL) : dryL;
        float wR = usePre ? preFilterR.process (dryR) : dryR;
        if (driveDb > 0.01f)
        {
            wL = std::tanh (wL * driveGain);
            wR = std::tanh (wR * driveGain);
        }

        const double jit = 1.0 + jitter * 0.35 * rng.nextBipolar();
        holdPhase += baseInc * std::max (0.1, jit);
        if (holdPhase >= 1.0 || targetRate >= 47999.0f)
        {
            holdPhase -= std::floor (holdPhase);
            holdL = (bits < 15.99f || conv != 0) ? quantize (wL) : wL;
            holdR = (bits < 15.99f || conv != 0) ? quantize (wR) : wR;
        }

        float outL = usePost ? postFilterL.process (holdL) : holdL;
        float outR = usePost ? postFilterR.process (holdR) : holdR;

        chL[i] = (dryL * (1.0f - mix) + outL * mix) * outGain;
        if (chR) chR[i] = (dryR * (1.0f - mix) + outR * mix) * outGain;

        if ((i & 3) == 0)
            scopeSamples[static_cast<size_t> (scopeWriteIdx++ & 127)].store (chL[i], std::memory_order_relaxed);
    }
}

void RareCrunchProcessor::setCurrentProgram (int index)
{
    currentProgram = std::clamp (index, 0, getNumPrograms() - 1);
    auto setP = [this] (const char* id, float val) {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (val));
    };
    if (currentProgram == 0) { setP ("bits", 12); setP ("rate", 26040); setP ("converter", 1); setP ("dither", 25); }
    else if (currentProgram == 1) { setP ("bits", 10); setP ("rate", 16000); setP ("converter", 1); setP ("postFilter", 8500); }
    else if (currentProgram == 2) { setP ("bits", 8); setP ("rate", 11025); setP ("converter", 2); setP ("dither", 0); }
    else { setP ("bits", 4); setP ("rate", 4500); setP ("converter", 2); setP ("jitter", 65); }
}

const juce::String RareCrunchProcessor::getProgramName (int index)
{
    static const char* names[] = { "12-Bit Sampler", "Dusty 12", "Game Console", "Broken Toy" };
    return names[std::clamp (index, 0, 3)];
}

void RareCrunchProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("themeId", themeId.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void RareCrunchProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (auto vt = juce::ValueTree::fromXml (*xml); vt.isValid())
        {
            themeId.store (static_cast<int> (vt.getProperty ("themeId", 0)));
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* RareCrunchProcessor::createEditor() { return new RareCrunchEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RareCrunchProcessor(); }
