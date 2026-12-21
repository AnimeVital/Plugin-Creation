#include "PluginProcessor.h"
#include <ui/RareUiKit.h>

namespace
{
class RareDriveEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RareDriveEditor (RareDriveProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p),
          header ("RM-07", "RARE DRIVE", "rare-drive", JucePlugin_VersionString, rare::ui::BrandPalette::accentDrive),
          inSlider (this, p.apvts.getParameter ("input")),
          outSlider (this, p.apvts.getParameter ("output")),
          kAttack (p.apvts, "attack", "ATTACK µs", this, rare::ui::BrandPalette::accentDrive),
          kRelease (p.apvts, "release", "RELEASE ms", this, rare::ui::BrandPalette::purple),
          kMix (p.apvts, "mix", "MIX %", this, rare::ui::BrandPalette::accentDrive),
          kScHpf (p.apvts, "scHpf", "SC HPF", this, rare::ui::BrandPalette::purple)
    {
        setLookAndFeel (&lnf);
        lnf.setAccent (rare::ui::BrandPalette::accentDrive);
        lnf.setShell (header.getShell());

        header.onShellChanged = [this] (rare::ui::ShellStyle s) {
            lnf.setShell (s);
            applyShellToControls (s);
            repaint();
        };
        addAndMakeVisible (header);

        inSlider.setSliderStyle (juce::Slider::LinearVertical);
        inSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
        inSlider.setColour (juce::Slider::trackColourId, rare::ui::BrandPalette::accentDrive);
        inSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (inSlider);
        inAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "input", inSlider);

        outSlider.setSliderStyle (juce::Slider::LinearVertical);
        outSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
        outSlider.setColour (juce::Slider::trackColourId, rare::ui::BrandPalette::yellow);
        outSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (outSlider);
        outAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "output", outSlider);

        ratioBox.addItemList ({ "4:1", "8:1", "12:1", "20:1", "ALL" }, 1);
        addAndMakeVisible (ratioBox);
        ratioAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "ratio", ratioBox);

        for (auto* k : getKnobs())
            addAndMakeVisible (*k);

        applyShellToControls (header.getShell());
        setSize (780, 460);
        startTimerHz (30);
    }

    ~RareDriveEditor() override { stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        const auto accent = rare::ui::BrandPalette::accentDrive;
        const auto sp = rare::ui::ShellPalette::forShell (header.getShell());
        rare::ui::RackGraphics::drawRackChassis (g, getLocalBounds(), header.getShell(), accent);

        // Edge slider labels
        g.setFont (lnf.makeFont (11.5f, true));
        g.setColour (accent);
        g.drawText ("INPUT", 18, 58, 84, 18, juce::Justification::centred);
        g.setColour (sp.textPrimary);
        g.drawText ("OUTPUT", getWidth() - 102, 58, 84, 18, juce::Justification::centred);

        // Recessed OLED Bay: Tube/clipper transfer curve + glowing pixel flame + GR meter
        auto oled = getLocalBounds().withTrimmedTop (58).withTrimmedLeft (112).withTrimmedRight (112).removeFromTop (148);
        rare::ui::RackGraphics::drawOledBezel (g, oled, accent, true);
        auto inner = oled.reduced (12, 8);

        const float inDb = proc.apvts.getRawParameterValue ("input")->load();
        const float driveNorm = std::clamp ((inDb + 24.0f) / 60.0f, 0.0f, 1.0f);
        const float gr = std::clamp (proc.grDb.load (std::memory_order_relaxed), 0.0f, 20.0f);
        const float grPct = gr / 20.0f;

        // Left half of OLED: Tube/Clipper Transfer Curve
        auto curveBox = inner.withWidth (170).withTrimmedBottom (32);
        g.setColour (accent.withAlpha (0.2f));
        g.drawRect (curveBox, 1);
        g.drawHorizontalLine (curveBox.getCentreY(), static_cast<float> (curveBox.getX()), static_cast<float> (curveBox.getRight()));
        g.drawVerticalLine (curveBox.getCentreX(), static_cast<float> (curveBox.getY()), static_cast<float> (curveBox.getBottom()));

        juce::Path curve;
        const float k = 1.0f + driveNorm * 4.5f;
        for (int i = 0; i <= 40; ++i)
        {
            const float xNorm = (static_cast<float> (i) / 40.0f) * 2.0f - 1.0f;
            const float yNorm = std::tanh (xNorm * k + 0.14f * driveNorm * xNorm * xNorm);
            const float px = curveBox.getX() + (xNorm * 0.5f + 0.5f) * curveBox.getWidth();
            const float py = curveBox.getCentreY() - yNorm * (curveBox.getHeight() * 0.44f);
            if (i == 0) curve.startNewSubPath (px, py);
            else curve.lineTo (px, py);
        }
        g.setColour (accent);
        g.strokePath (curve, juce::PathStrokeType (2.2f));

        // Glowing 8-bit pixel flame sprite reacting to drive + GR
        const bool tallFlame = (driveNorm > 0.45f || grPct > 0.25f) && (std::sin (animPhase * 2.8f) > -0.2f);
        static const char* kFlameHi[9] = {
            "...R....",
            "..RRO...",
            "..ROOR..",
            ".ROYYOR.",
            ".RYYYYR.",
            "ROYYYYOR",
            "ROYYYYOR",
            ".RYYYYR.",
            "..RRRR.."
        };
        static const char* kFlameLo[9] = {
            "........",
            "...R....",
            "..ROR...",
            ".ROYYR..",
            ".RYYYYR.",
            "ROYYYYOR",
            "ROYYYYOR",
            ".RYYYYR.",
            "..RRRR.."
        };
        rare::ui::RackGraphics::drawPixelSprite (
            g, static_cast<float> (inner.getRight() - 56), static_cast<float> (inner.getY() + 10), 5.0f,
            tallFlame ? kFlameHi : kFlameLo, 9, 8, [&] (char ch) -> juce::Colour {
                if (ch == 'R') return rare::ui::BrandPalette::accentStop;
                if (ch == 'O') return accent;
                if (ch == 'Y') return rare::ui::BrandPalette::yellow;
                return juce::Colours::transparentBlack;
            });

        // GR readout + Horizontal GR bar at bottom of OLED
        g.setColour (rare::ui::BrandPalette::cream);
        g.setFont (lnf.makeFont (11.5f, true));
        g.drawText ("GR: -" + juce::String (gr, 1) + " dB", curveBox.getRight() + 14, inner.getY() + 10, 170, 18, juce::Justification::centredLeft);
        g.setColour (accent);
        g.setFont (lnf.makeFont (10.5f, false));
        g.drawText ("DRIVE HEAT: " + juce::String (static_cast<int> (std::round (driveNorm * 100.0f))) + "%",
                    curveBox.getRight() + 14, inner.getY() + 32, 170, 16, juce::Justification::centredLeft);

        auto grBar = inner.removeFromBottom (22).reduced (0, 3);
        g.setColour (juce::Colour (0xFF1D1916));
        g.fillRoundedRectangle (grBar.toFloat(), 3.0f);
        const float fillW = grBar.getWidth() * grPct;
        g.setColour (accent);
        g.fillRoundedRectangle (grBar.getRight() - fillW, static_cast<float> (grBar.getY() + 2), fillW, static_cast<float> (grBar.getHeight() - 4), 2.0f);
    }

    void resized() override
    {
        header.setBounds (getLocalBounds().removeFromTop (48));

        inSlider.setBounds (18, 80, 84, getHeight() - 102);
        outSlider.setBounds (getWidth() - 102, 80, 84, getHeight() - 102);

        auto center = getLocalBounds().withTrimmedTop (216).withTrimmedBottom (16).withTrimmedLeft (112).withTrimmedRight (112);
        ratioBox.setBounds (center.removeFromTop (34).reduced (4, 2));
        center.removeFromTop (10);
        auto knobs = getKnobs();
        const int kw = center.getWidth() / 4;
        for (int i = 0; i < 4; ++i)
            knobs[static_cast<size_t> (i)]->setBounds (center.getX() + i * kw, center.getY(), kw - 4, 165);
    }

private:
    std::array<rare::ui::LabeledKnob*, 4> getKnobs()
    {
        return { &kAttack, &kRelease, &kMix, &kScHpf };
    }

    void applyShellToControls (rare::ui::ShellStyle s)
    {
        const auto sp = rare::ui::ShellPalette::forShell (s);
        inSlider.setColour (juce::Slider::textBoxTextColourId, sp.textPrimary);
        outSlider.setColour (juce::Slider::textBoxTextColourId, sp.textPrimary);
        for (auto* k : getKnobs())
            k->applyShell (s);
    }

    void timerCallback() override { animPhase += 0.14f; repaint(); }

    RareDriveProcessor& proc;
    rare::ui::RareLookAndFeel lnf;
    rare::ui::RackHeaderBar header;
    rare::ui::AutomatableSlider inSlider, outSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inAtt, outAtt;
    juce::ComboBox ratioBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ratioAtt;
    rare::ui::LabeledKnob kAttack, kRelease, kMix, kScHpf;
    float animPhase = 0.0f;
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
