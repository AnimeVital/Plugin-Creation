#include "PluginProcessor.h"
#include <ui/RareUiKit.h>
#include <ui/RareUpdateChecker.h>

namespace
{
class RareVinylEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RareVinylEditor (RareVinylProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p),
          noiseOnlyBtn ("Noise Only", this, p.apvts.getParameter ("noiseOnly")),
          kCrackle (p.apvts, "crackle", "CRACKLE", this),
          kDensity (p.apvts, "density", "DENSITY", this),
          kCrackleTone (p.apvts, "crackleTone", "CRK TONE", this),
          kHiss (p.apvts, "hiss", "HISS", this, true),
          kHissTone (p.apvts, "hissTone", "HISS TONE", this, true),
          kRumble (p.apvts, "rumble", "RUMBLE", this, true),
          kWow (p.apvts, "wow", "WOW", this),
          kFlutter (p.apvts, "flutter", "FLUTTER", this),
          kAge (p.apvts, "age", "AGE", this),
          kWidth (p.apvts, "width", "WIDTH", this, true),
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

        newVinylBtn.setButtonText ("New Vinyl");
        newVinylBtn.onClick = [this] { proc.regenerateSeed(); repaint(); };
        addAndMakeVisible (newVinylBtn);

        noiseOnlyBtn.setClickingTogglesState (true);
        addAndMakeVisible (noiseOnlyBtn);
        noiseOnlyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "noiseOnly", noiseOnlyBtn);

        for (auto* k : { &kCrackle, &kDensity, &kCrackleTone, &kHiss, &kHissTone, &kRumble,
                         &kWow, &kFlutter, &kAge, &kWidth, &kMix, &kOutput })
            addAndMakeVisible (*k);

        setSize (760, 440);
        startTimerHz (30);
    }

    ~RareVinylEditor() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (rare::ui::BrandPalette::bg);
        const bool is8 = lnf.isEightBit();

        // Header bar
        auto header = getLocalBounds().removeFromTop (44);
        g.setColour (rare::ui::BrandPalette::ink);
        g.fillRect (header);
        g.setColour (is8 ? rare::ui::BrandPalette::cream : rare::ui::BrandPalette::border);
        g.drawHorizontalLine (header.getBottom() - 1, 0.0f, static_cast<float> (getWidth()));

        g.setColour (rare::ui::BrandPalette::purple);
        g.fillRect (14, 11, 52, 22);
        g.setColour (rare::ui::BrandPalette::cream);
        g.setFont (lnf.makeFont (12.0f, true));
        g.drawText ("RARE", 14, 11, 52, 22, juce::Justification::centred);

        g.setFont (lnf.makeFont (16.0f, true));
        g.drawText ("RARE VINYL", 76, 10, 220, 24, juce::Justification::centredLeft);

        // Turntable visual area
        auto vis = getLocalBounds().withTrimmedTop (56).withTrimmedBottom (56).removeFromLeft (240).reduced (14, 8);
        g.setColour (rare::ui::BrandPalette::ink);
        if (is8) { g.fillRect (vis); g.setColour (rare::ui::BrandPalette::cream); g.drawRect (vis, 2); }
        else { g.fillRoundedRectangle (vis.toFloat(), 8.0f); g.setColour (rare::ui::BrandPalette::border); g.drawRoundedRectangle (vis.toFloat(), 8.0f, 1.0f); }

        auto cx = vis.getCentreX() * 1.0f;
        auto cy = vis.getCentreY() * 1.0f;
        auto R = juce::jmin (vis.getWidth(), vis.getHeight()) * 0.42f;

        if (is8)
        {
            for (float r = R; r >= 26.0f; r -= 12.0f)
            {
                g.setColour (r == R ? rare::ui::BrandPalette::cream : rare::ui::BrandPalette::border);
                g.drawRect (cx - r, cy - r, r * 2.0f, r * 2.0f, r == R ? 2.0f : 1.0f);
            }
            g.setColour (rare::ui::BrandPalette::purple);
            g.fillRect (cx - 18.0f, cy - 18.0f, 36.0f, 36.0f);
            g.setColour (rare::ui::BrandPalette::yellow);
            auto px = cx + std::cos (angle) * (R * 0.65f);
            auto py = cy + std::sin (angle) * (R * 0.65f);
            g.fillRect (std::round (px) - 3.0f, std::round (py) - 3.0f, 6.0f, 6.0f);
        }
        else
        {
            g.setColour (rare::ui::BrandPalette::cream);
            g.drawEllipse (cx - R, cy - R, R * 2.0f, R * 2.0f, 1.5f);
            for (float r = R - 10.0f; r >= 28.0f; r -= 9.0f)
            {
                g.setColour (rare::ui::BrandPalette::border);
                g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, 1.0f);
            }
            juce::Path arc;
            arc.addCentredArc (cx, cy, R - 16.0f, R - 16.0f, 0.0f, angle, angle + 0.7f, true);
            g.setColour (rare::ui::BrandPalette::yellow);
            g.strokePath (arc, juce::PathStrokeType (2.2f));
            g.setColour (rare::ui::BrandPalette::purple);
            g.fillEllipse (cx - 20.0f, cy - 20.0f, 40.0f, 40.0f);
        }

        // Dust speck flash on crackle
        if (proc.cracklePulse.load (std::memory_order_relaxed) > 0.05f)
        {
            g.setColour (rare::ui::BrandPalette::yellow);
            auto dx = cx + std::cos (angle * 3.1f) * (R * 0.55f);
            auto dy = cy + std::sin (angle * 2.7f) * (R * 0.55f);
            g.fillRect (dx - 3.0f, dy - 3.0f, is8 ? 6.0f : 3.5f, is8 ? 6.0f : 3.5f);
        }
    }

    void resized() override
    {
        auto top = getLocalBounds().removeFromTop (44);
        themeBtn.setBounds (top.removeFromRight (96).reduced (8, 8));
        updateControl.setBounds (top.removeFromRight (176).reduced (4, 8));

        auto leftBottom = getLocalBounds().removeFromLeft (240).removeFromBottom (52).reduced (14, 10);
        newVinylBtn.setBounds (leftBottom.removeFromLeft (106));
        leftBottom.removeFromLeft (6);
        noiseOnlyBtn.setBounds (leftBottom);

        auto grid = getLocalBounds().withTrimmedTop (56).withTrimmedLeft (244).reduced (12, 8);
        const int cols = 4, rows = 3;
        const int cw = grid.getWidth() / cols;
        const int ch = grid.getHeight() / rows;
        rare::ui::LabeledKnob* knobs[] = {
            &kCrackle, &kDensity, &kCrackleTone, &kAge,
            &kHiss, &kHissTone, &kRumble, &kWidth,
            &kWow, &kFlutter, &kMix, &kOutput
        };
        for (int i = 0; i < 12; ++i)
            knobs[i]->setBounds (grid.getX() + (i % cols) * cw, grid.getY() + (i / cols) * ch, cw - 6, ch - 6);
    }

private:
    void timerCallback() override
    {
        angle += 0.045f;
        if (angle > juce::MathConstants<float>::twoPi)
            angle -= juce::MathConstants<float>::twoPi;
        proc.cracklePulse.store (proc.cracklePulse.load (std::memory_order_relaxed) * 0.75f, std::memory_order_relaxed);
        repaint();
    }

    RareVinylProcessor& proc;
    rare::ui::RareLookAndFeel lnf;
    rare::ui::UpdateControl updateControl { "rare-vinyl", JucePlugin_VersionString };
    juce::TextButton themeBtn, newVinylBtn;
    rare::ui::AutomatableButton noiseOnlyBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> noiseOnlyAtt;
    rare::ui::LabeledKnob kCrackle, kDensity, kCrackleTone, kHiss, kHissTone, kRumble;
    rare::ui::LabeledKnob kWow, kFlutter, kAge, kWidth, kMix, kOutput;
    float angle = 0.0f;
};
} // namespace

RareVinylProcessor::RareVinylProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout RareVinylProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    auto pct = [] (const char* id, const char* name, float def) {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
                                                            juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), def);
    };
    params.push_back (pct ("crackle", "Crackle", 35.0f));
    params.push_back (pct ("density", "Crackle Density", 30.0f));
    params.push_back (pct ("crackleTone", "Crackle Tone", 55.0f));
    params.push_back (pct ("hiss", "Hiss", 25.0f));
    params.push_back (pct ("hissTone", "Hiss Tone", 50.0f));
    params.push_back (pct ("rumble", "Rumble", 20.0f));
    params.push_back (pct ("wow", "Wow", 20.0f));
    params.push_back (pct ("flutter", "Flutter", 10.0f));
    params.push_back (pct ("age", "Age", 0.0f));
    params.push_back (pct ("width", "Noise Stereo Width", 70.0f));
    params.push_back (pct ("mix", "Mix", 100.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output",
                                                                   juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "noiseOnly", 1 }, "Noise Only", false));
    return { params.begin(), params.end() };
}

void RareVinylProcessor::regenerateSeed()
{
    uint64_t next = seed.load (std::memory_order_relaxed) * 6364136223846793005ULL + 1442695040888963407ULL;
    if (next == 0) next = 0x123456789ABCDEFULL;
    seed.store (next, std::memory_order_relaxed);
    rngL.reset (next);
    rngR.reset (next ^ 0x9E3779B97F4A7C15ULL);
}

void RareVinylProcessor::prepareToPlay (double sampleRate, int)
{
    sr = std::max (8000.0, sampleRate);
    const uint64_t s = seed.load (std::memory_order_relaxed);
    rngL.reset (s);
    rngR.reset (s ^ 0x9E3779B97F4A7C15ULL);
    modDelay.prepare (sr, 2, 60.0);
    modDelay.reset (s);
    hissFilterL.reset(); hissFilterR.reset();
    crackleFilterL.reset(); crackleFilterR.reset();
    rumbleLpL.setCoefficients (rare::dsp::DoubleBiquad::Type::LowPass, sr, 65.0, 0.707);
    rumbleLpR.setCoefficients (rare::dsp::DoubleBiquad::Type::LowPass, sr, 65.0, 0.707);
    dcL.prepare (sr, 18.0);
    dcR.prepare (sr, 18.0);
    crackleEnvL = crackleEnvR = 0.0f;
    platterPhase = 0.0;
}

bool RareVinylProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void RareVinylProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    if (numCh == 0 || numSamples == 0) return;

    const float age = apvts.getRawParameterValue ("age")->load() * 0.01f;
    const float mix = apvts.getRawParameterValue ("mix")->load() * 0.01f;
    const float outDb = apvts.getRawParameterValue ("output")->load();
    const bool noiseOnly = apvts.getRawParameterValue ("noiseOnly")->load() > 0.5f;

    const float crackle = std::clamp (apvts.getRawParameterValue ("crackle")->load() * 0.01f + age * 0.45f, 0.0f, 1.0f);
    const float density = std::clamp (apvts.getRawParameterValue ("density")->load() * 0.01f + age * 0.4f, 0.0f, 1.0f);
    const float crackleTone = apvts.getRawParameterValue ("crackleTone")->load() * 0.01f;
    const float hiss = std::clamp (apvts.getRawParameterValue ("hiss")->load() * 0.01f + age * 0.4f, 0.0f, 1.0f);
    const float hissTone = apvts.getRawParameterValue ("hissTone")->load() * 0.01f;
    const float rumble = std::clamp (apvts.getRawParameterValue ("rumble")->load() * 0.01f + age * 0.35f, 0.0f, 1.0f);
    const float wow = apvts.getRawParameterValue ("wow")->load() * 0.01f;
    const float flutter = apvts.getRawParameterValue ("flutter")->load() * 0.01f;
    const float width = apvts.getRawParameterValue ("width")->load() * 0.01f;

    // Bit-identical pass-through when completely inactive
    if (! noiseOnly && std::abs (outDb) < 1e-4f &&
        (mix < 1e-5f || (crackle < 1e-5f && hiss < 1e-5f && rumble < 1e-5f && wow < 1e-5f && flutter < 1e-5f)))
    {
        return;
    }

    const double hissFreq = 1200.0 + hissTone * 10000.0;
    const double crackleFreq = 900.0 + crackleTone * 7500.0;
    hissFilterL.setCoefficients (rare::dsp::DoubleBiquad::Type::BandPass, sr, hissFreq, 0.55);
    hissFilterR.setCoefficients (rare::dsp::DoubleBiquad::Type::BandPass, sr, hissFreq, 0.55);
    crackleFilterL.setCoefficients (rare::dsp::DoubleBiquad::Type::BandPass, sr, crackleFreq, 0.85);
    crackleFilterR.setCoefficients (rare::dsp::DoubleBiquad::Type::BandPass, sr, crackleFreq, 0.85);

    const float outGain = juce::Decibels::decibelsToGain (outDb);
    const float eventProb = static_cast<float> ((0.5 + density * density * 45.0) / sr);
    const float decay = static_cast<float> (std::exp (-1.0 / (0.0018 * sr)));
    const double platterInc = 2.0 * juce::MathConstants<double>::pi * 0.5555555 / sr;

    rare::dsp::ModulatedDelay::Params mp;
    mp.wow = noiseOnly ? 0.0f : wow * mix;
    mp.flutter = noiseOnly ? 0.0f : flutter * mix;
    mp.depth = 1.0f;

    auto* chL = buffer.getWritePointer (0);
    auto* chR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    float maxCrk = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        float inL = noiseOnly ? 0.0f : chL[i];
        float inR = noiseOnly ? 0.0f : (chR ? chR[i] : inL);

        if (! noiseOnly)
            modDelay.processFrame (inL, inR, mp);

        // Poisson crackle impulses
        if (rngL.nextUniform() < eventProb)
        {
            const float amp = (rngL.nextUniform() < 0.08f) ? 0.9f : (0.15f + 0.55f * rngL.nextUniform());
            crackleEnvL = std::max (crackleEnvL, amp);
            crackleSignL = rngL.nextBipolar() >= 0.0f ? 1.0f : -1.0f;
            maxCrk = std::max (maxCrk, amp);
        }
        if (rngR.nextUniform() < eventProb)
        {
            const float amp = (rngR.nextUniform() < 0.08f) ? 0.9f : (0.15f + 0.55f * rngR.nextUniform());
            crackleEnvR = std::max (crackleEnvR, amp);
            crackleSignR = rngR.nextBipolar() >= 0.0f ? 1.0f : -1.0f;
        }
        crackleEnvL *= decay;
        crackleEnvR *= decay;

        const float nL = rngL.nextBipolar();
        const float nR = rngR.nextBipolar();
        const float crkL = crackleFilterL.process (crackleEnvL * crackleSignL * (0.4f + 0.6f * std::abs (nL))) * crackle * 0.45f;
        const float crkR = crackleFilterR.process (crackleEnvR * crackleSignR * (0.4f + 0.6f * std::abs (nR))) * crackle * 0.45f;

        const float hL = hissFilterL.process (nL) * hiss * 0.06f;
        const float hR = hissFilterR.process (nR) * hiss * 0.06f;

        platterPhase += platterInc;
        if (platterPhase > juce::MathConstants<double>::twoPi) platterPhase -= juce::MathConstants<double>::twoPi;
        const float platterMod = 0.6f + 0.4f * static_cast<float> (std::sin (platterPhase));
        const float rL = dcL.process (rumbleLpL.process (nL)) * rumble * 0.14f * platterMod;
        const float rR = dcR.process (rumbleLpR.process (nR)) * rumble * 0.14f * platterMod;

        float rawNoiseL = crkL + hL + rL;
        float rawNoiseR = crkR + hR + rR;

        // Stereo width matrix on noise
        const float mid = 0.5f * (rawNoiseL + rawNoiseR);
        const float side = 0.5f * (rawNoiseL - rawNoiseR) * width;
        const float noiseScale = noiseOnly ? 1.0f : mix;

        chL[i] = (inL + (mid + side) * noiseScale) * outGain;
        if (chR) chR[i] = (inR + (mid - side) * noiseScale) * outGain;
    }

    if (maxCrk > 0.01f)
        cracklePulse.store (maxCrk, std::memory_order_relaxed);
}

void RareVinylProcessor::setCurrentProgram (int index)
{
    currentProgram = std::clamp (index, 0, getNumPrograms() - 1);
    auto setP = [this] (const char* id, float val) {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (val));
    };
    if (currentProgram == 0) { setP ("crackle", 15); setP ("density", 15); setP ("hiss", 12); setP ("rumble", 10); setP ("wow", 8); setP ("flutter", 5); setP ("age", 0); }
    else if (currentProgram == 1) { setP ("crackle", 45); setP ("density", 35); setP ("hiss", 30); setP ("rumble", 25); setP ("wow", 22); setP ("flutter", 12); setP ("age", 25); }
    else if (currentProgram == 2) { setP ("crackle", 70); setP ("density", 65); setP ("hiss", 55); setP ("rumble", 45); setP ("wow", 35); setP ("flutter", 22); setP ("age", 60); }
    else if (currentProgram == 3) { setP ("crackle", 30); setP ("density", 25); setP ("hiss", 50); setP ("rumble", 35); setP ("wow", 18); setP ("flutter", 8); setP ("age", 15); }
    else { setP ("crackle", 50); setP ("density", 40); setP ("hiss", 35); setP ("rumble", 40); setP ("wow", 75); setP ("flutter", 45); setP ("age", 35); }
}

const juce::String RareVinylProcessor::getProgramName (int index)
{
    static const char* names[] = { "Clean Spin", "Dusty Crate", "Thrift Store", "Rainy Night", "Warped Record" };
    return names[std::clamp (index, 0, 4)];
}

void RareVinylProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("themeId", themeId.load(), nullptr);
    state.setProperty ("seed", static_cast<juce::int64> (seed.load()), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void RareVinylProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto vt = juce::ValueTree::fromXml (*xml);
        if (vt.isValid())
        {
            themeId.store (static_cast<int> (vt.getProperty ("themeId", 0)));
            seed.store (static_cast<uint64_t> (static_cast<juce::int64> (vt.getProperty ("seed", static_cast<juce::int64> (0x8B17A4F2C19E3D01ULL)))));
            apvts.replaceState (vt);
        }
    }
}

juce::AudioProcessorEditor* RareVinylProcessor::createEditor() { return new RareVinylEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RareVinylProcessor(); }
