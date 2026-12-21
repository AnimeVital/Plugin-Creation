#include "PluginProcessor.h"
#include <ui/RareUiKit.h>

namespace
{
class RareStopEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RareStopEditor (RareStopProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p),
          header ("RM-05", "RARE STOP", "rare-stop", JucePlugin_VersionString, rare::ui::BrandPalette::accentStop),
          triggerBtn ("STOP", this, p.apvts.getParameter ("trigger")),
          kStopMs (p.apvts, "stopMs", "STOP MS", this, rare::ui::BrandPalette::accentStop),
          kStartMs (p.apvts, "startMs", "START MS", this, rare::ui::BrandPalette::accentStop),
          kTone (p.apvts, "tone", "TONE", this, rare::ui::BrandPalette::yellow),
          kMix (p.apvts, "mix", "MIX", this, rare::ui::BrandPalette::purple),
          kOutput (p.apvts, "output", "OUTPUT", this, rare::ui::BrandPalette::cream)
    {
        setLookAndFeel (&lnf);
        lnf.setAccent (rare::ui::BrandPalette::accentStop);
        lnf.setShell (header.getShell());

        header.onShellChanged = [this] (rare::ui::ShellStyle s) {
            lnf.setShell (s);
            applyShellToKnobs (s);
            repaint();
        };
        addAndMakeVisible (header);

        modeBox.addItemList ({ "Tape Stop", "Spin Up", "Scratch", "Rewind", "Backspin" }, 1);
        addAndMakeVisible (modeBox);
        modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "mode", modeBox);

        curveBox.addItemList ({ "Linear", "Exponential", "Heavy Platter" }, 1);
        addAndMakeVisible (curveBox);
        curveAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "curve", curveBox);

        scratchBox.addItemList ({ "Baby", "Chirp", "Transform", "Rewind" }, 1);
        addAndMakeVisible (scratchBox);
        scratchAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "scratchPattern", scratchBox);

        syncBox.addItemList ({ "Free ms", "1/4 Beat", "1/2 Beat", "1 Bar", "2 Bars" }, 1);
        addAndMakeVisible (syncBox);
        syncAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "syncDiv", syncBox);

        // Giant tactile Arcade Red STOP plunger button (right-click automatable)
        triggerBtn.setClickingTogglesState (true);
        triggerBtn.setColour (juce::TextButton::buttonColourId, rare::ui::BrandPalette::accentStop);
        triggerBtn.setColour (juce::TextButton::buttonOnColourId, rare::ui::BrandPalette::accentStop.darker (0.28f));
        triggerBtn.setColour (juce::TextButton::textColourOffId, rare::ui::BrandPalette::cream);
        triggerBtn.setColour (juce::TextButton::textColourOnId, rare::ui::BrandPalette::yellow);
        triggerBtn.setTooltip ("Press to engage Tape Stop / Scratch — right-click to automate in DAW");
        addAndMakeVisible (triggerBtn);
        triggerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "trigger", triggerBtn);

        for (auto* k : getKnobs())
            addAndMakeVisible (*k);

        applyShellToKnobs (header.getShell());
        setSize (780, 460);
        startTimerHz (30);
    }

    ~RareStopEditor() override { stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        const auto accent = rare::ui::BrandPalette::accentStop;
        rare::ui::RackGraphics::drawRackChassis (g, getLocalBounds(), header.getShell(), accent);

        // Recessed OLED showing pitch-drop curve + skidding pixel cassette throwing sparks
        auto oled = getLocalBounds().withTrimmedTop (96).removeFromTop (170).removeFromLeft (460).reduced (18, 4);
        rare::ui::RackGraphics::drawOledBezel (g, oled, accent, true);
        auto inner = oled.reduced (12, 8);

        const float spd = proc.currentSpeed.load (std::memory_order_relaxed);
        const int curve = static_cast<int> (proc.apvts.getRawParameterValue ("curve")->load());

        // Pitch-drop curve trace
        juce::Path p;
        for (int i = 0; i <= 48; ++i)
        {
            const float t = static_cast<float> (i) / 48.0f;
            float shaped = t;
            if (curve == 1) shaped = t * t;
            else if (curve == 2) shaped = t * t * (3.0f - 2.0f * t);
            const float x = inner.getX() + t * (inner.getWidth() - 120.0f);
            const float y = inner.getY() + 18.0f + shaped * (inner.getHeight() - 48.0f);
            if (i == 0) p.startNewSubPath (x, y);
            else p.lineTo (x, y);
        }
        g.setColour (accent.withAlpha (0.85f));
        g.strokePath (p, juce::PathStrokeType (2.2f));

        // Pixel cassette skidding and throwing sparks while braking
        const bool braking = (spd < 0.96f);
        const float skidOffset = braking ? std::sin (animPhase * 4.5f) * 3.0f : 0.0f;
        static const char* kCassette[6] = {
            "CCCCCCCCCC",
            "CWWCCCCWWC",
            "CWWCCCCWWC",
            "CCCCCCCCCC",
            "CCRRRRRRCC",
            ".CCCCCCCC."
        };
        const float cx = static_cast<float> (inner.getRight() - 102) + skidOffset;
        const float cy = static_cast<float> (inner.getCentreY() - 18);
        rare::ui::RackGraphics::drawPixelSprite (
            g, cx, cy, 4.5f, kCassette, 6, 10, [&] (char ch) -> juce::Colour {
                if (ch == 'C') return rare::ui::BrandPalette::cream;
                if (ch == 'W') return rare::ui::BrandPalette::oledBg;
                if (ch == 'R') return accent;
                return juce::Colours::transparentBlack;
            });

        if (braking)
        {
            for (int s = 0; s < 5; ++s)
            {
                const float sx = cx - 6.0f - std::fmod (animPhase * 18.0f + s * 9.0f, 32.0f);
                const float sy = cy + 20.0f - std::abs (std::sin (animPhase * 3.0f + s)) * 12.0f;
                g.setColour (s % 2 == 0 ? rare::ui::BrandPalette::yellow : accent);
                g.fillRect (sx, sy, 4.0f, 4.0f);
            }
        }

        // Speed readout
        g.setFont (lnf.makeFont (20.0f, true));
        g.setColour (rare::ui::BrandPalette::cream);
        g.drawText (juce::String (spd, 2) + "x", inner.getRight() - 104, inner.getBottom() - 34, 98, 22, juce::Justification::centredRight);
        g.setFont (lnf.makeFont (10.5f, true));
        g.setColour (braking ? accent : rare::ui::BrandPalette::yellow);
        g.drawText (spd < -0.05f ? "REVERSE" : (spd < 0.05f ? "STOPPED" : (braking ? "BRAKING!" : "LIVE")),
                    inner.getX() + 4, inner.getBottom() - 18, 120, 16, juce::Justification::centredLeft);

        // Recessed bezel ring around the giant Arcade Red STOP plunger button
        auto plungerZone = triggerBtn.getBounds().expanded (6);
        g.setColour (juce::Colour (0xFF0A0908));
        g.fillRoundedRectangle (plungerZone.toFloat(), 14.0f);
        g.setColour (accent.withAlpha (0.5f));
        g.drawRoundedRectangle (plungerZone.toFloat(), 14.0f, 1.5f);
    }

    void resized() override
    {
        header.setBounds (getLocalBounds().removeFromTop (48));

        auto bar = getLocalBounds().withTrimmedTop (54).removeFromTop (36).reduced (18, 4);
        modeBox.setBounds (bar.removeFromLeft (145));
        bar.removeFromLeft (8);
        syncBox.setBounds (bar.removeFromLeft (120));
        bar.removeFromLeft (8);
        curveBox.setBounds (bar.removeFromLeft (140));
        bar.removeFromLeft (8);
        scratchBox.setBounds (bar.removeFromLeft (120));

        auto rightBay = getLocalBounds().withTrimmedTop (96).removeFromTop (170).withTrimmedLeft (468).reduced (22, 16);
        triggerBtn.setBounds (rightBay);

        auto knobsArea = getLocalBounds().withTrimmedTop (276).withTrimmedBottom (16).reduced (18, 6);
        auto knobs = getKnobs();
        const int kw = knobsArea.getWidth() / 5;
        for (int i = 0; i < 5; ++i)
            knobs[static_cast<size_t> (i)]->setBounds (knobsArea.getX() + i * kw, knobsArea.getY(), kw - 6, 150);
    }

private:
    std::array<rare::ui::LabeledKnob*, 5> getKnobs()
    {
        return { &kStopMs, &kStartMs, &kTone, &kMix, &kOutput };
    }

    void applyShellToKnobs (rare::ui::ShellStyle s)
    {
        for (auto* k : getKnobs())
            k->applyShell (s);
    }

    void timerCallback() override { animPhase += 0.12f; repaint(); }

    RareStopProcessor& proc;
    rare::ui::RareLookAndFeel lnf;
    rare::ui::RackHeaderBar header;
    juce::ComboBox modeBox, curveBox, scratchBox, syncBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt, curveAtt, scratchAtt, syncAtt;
    rare::ui::AutomatableButton triggerBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> triggerAtt;
    rare::ui::LabeledKnob kStopMs, kStartMs, kTone, kMix, kOutput;
    float animPhase = 0.0f;
};
} // namespace

RareStopProcessor::RareStopProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout RareStopProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "trigger", 1 }, "Trigger", false));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode",
                                                               juce::StringArray { "Tape Stop", "Spin Up", "Scratch", "Rewind", "Backspin" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "syncDiv", 1 }, "Sync Length",
                                                               juce::StringArray { "Free ms", "1/4 Beat", "1/2 Beat", "1 Bar", "2 Bars" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "curve", 1 }, "Curve",
                                                               juce::StringArray { "Linear", "Exponential", "Heavy Platter" }, 2));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "scratchPattern", 1 }, "Scratch Pattern",
                                                               juce::StringArray { "Baby", "Chirp", "Transform", "Rewind" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "stopMs", 1 }, "Stop Time",
                                                              juce::NormalisableRange<float> (20.0f, 4000.0f, 1.0f, 0.45f), 500.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "startMs", 1 }, "Start Time",
                                                              juce::NormalisableRange<float> (20.0f, 4000.0f, 1.0f, 0.45f), 350.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tone", 1 }, "Tone",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 65.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix",
                                                              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output",
                                                              juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    return { p.begin(), p.end() };
}

void RareStopProcessor::prepareToPlay (double sampleRate, int)
{
    sr = std::max (8000.0, sampleRate);
    // Pre-allocate up to 16 seconds stereo (power of 2) — zero audio-thread allocations
    const int needed = static_cast<int> (std::ceil (sr * 16.0));
    ringSize = 1;
    while (ringSize < needed) ringSize <<= 1;
    ringMask = ringSize - 1;
    ringL.assign (static_cast<size_t> (ringSize), 0.0f);
    ringR.assign (static_cast<size_t> (ringSize), 0.0f);
    writePos = 0;
    readPos = 0.0;
    effectProgress = 0.0;
    returnBlend = 1.0f;
    wasTriggered = false;
    midiHeld = false;
    toneFilterL.reset();
    toneFilterR.reset();
    currentSpeed.store (1.0f, std::memory_order_relaxed);
}

bool RareStopProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && layouts.getMainInputChannelSet() == out;
}

float RareStopProcessor::readHermite (int ch, double pos) const noexcept
{
    const int i0 = static_cast<int> (std::floor (pos));
    const float frac = static_cast<float> (pos - static_cast<double> (i0));
    const auto& buf = (ch == 0) ? ringL : ringR;
    const float y0 = buf[static_cast<size_t> ((i0 - 1) & ringMask)];
    const float y1 = buf[static_cast<size_t> (i0 & ringMask)];
    const float y2 = buf[static_cast<size_t> ((i0 + 1) & ringMask)];
    const float y3 = buf[static_cast<size_t> ((i0 + 2) & ringMask)];
    const float c0 = y1;
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

void RareStopProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    if (numCh == 0 || numSamples == 0) return;

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isNoteOn()) midiHeld = true;
        else if (msg.isNoteOff()) midiHeld = false;
    }

    const bool paramTrig = apvts.getRawParameterValue ("trigger")->load() > 0.5f;
    const bool triggered = paramTrig || midiHeld;
    const int mode = static_cast<int> (apvts.getRawParameterValue ("mode")->load());
    const int syncDiv = static_cast<int> (apvts.getRawParameterValue ("syncDiv")->load());
    const int curve = static_cast<int> (apvts.getRawParameterValue ("curve")->load());
    const int scratchPat = static_cast<int> (apvts.getRawParameterValue ("scratchPattern")->load());
    const float stopMs = apvts.getRawParameterValue ("stopMs")->load();
    const float tone = apvts.getRawParameterValue ("tone")->load() * 0.01f;
    const float mix = apvts.getRawParameterValue ("mix")->load() * 0.01f;
    const float outDb = apvts.getRawParameterValue ("output")->load();

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition(); pos.hasValue() && pos->getBpm().hasValue())
            bpm = std::clamp (*pos->getBpm(), 40.0, 240.0);

    double durSec = stopMs * 0.001;
    if (syncDiv == 1) durSec = (60.0 / bpm) * 0.25;
    else if (syncDiv == 2) durSec = (60.0 / bpm) * 0.5;
    else if (syncDiv == 3) durSec = (60.0 / bpm) * 4.0;
    else if (syncDiv == 4) durSec = (60.0 / bpm) * 8.0;
    const double progInc = 1.0 / std::max (64.0, durSec * sr);
    const float crossfadeInc = static_cast<float> (1.0 / std::max (16.0, 0.015 * sr));
    const float outGain = juce::Decibels::decibelsToGain (outDb);

    auto* chL = buffer.getWritePointer (0);
    auto* chR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    // Bit-identical idle pass-through when completely disengaged
    if (! triggered && returnBlend >= 0.9999f && std::abs (outDb) < 0.01f)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            ringL[static_cast<size_t> (writePos)] = chL[i];
            ringR[static_cast<size_t> (writePos)] = chR ? chR[i] : chL[i];
            writePos = (writePos + 1) & ringMask;
        }
        wasTriggered = false;
        currentSpeed.store (1.0f, std::memory_order_relaxed);
        return;
    }

    float lastSpd = 1.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = chL[i];
        const float inR = chR ? chR[i] : inL;
        ringL[static_cast<size_t> (writePos)] = inL;
        ringR[static_cast<size_t> (writePos)] = inR;

        if (triggered && ! wasTriggered)
        {
            readPos = static_cast<double> (writePos) - 4.0;
            effectProgress = 0.0;
        }
        wasTriggered = triggered;

        float speed = 1.0f;
        float faderGain = 1.0f;

        if (triggered)
        {
            returnBlend = std::max (0.0f, returnBlend - crossfadeInc);
            effectProgress = std::min (1.0, effectProgress + progInc);
            double shaped = effectProgress;
            if (curve == 1) shaped = effectProgress * effectProgress;
            else if (curve == 2) shaped = effectProgress * effectProgress * (3.0 - 2.0 * effectProgress);

            if (mode == 0) // Tape Stop
                speed = static_cast<float> (std::max (0.0, 1.0 - shaped));
            else if (mode == 1) // Spin Up
                speed = static_cast<float> (shaped);
            else if (mode == 2) // Scratch
            {
                const double cyc = effectProgress * (scratchPat == 2 ? 8.0 : 4.0) * juce::MathConstants<double>::twoPi;
                speed = static_cast<float> (std::sin (cyc) * 1.6);
                if (scratchPat == 1 && speed < 0.0f) faderGain = 0.0f; // Chirp mute backstroke
                else if (scratchPat == 2 && std::sin (cyc * 2.0) < 0.0) faderGain = 0.0f; // Transform gate
                if (effectProgress >= 0.999) effectProgress = 0.0;
            }
            else if (mode == 3) // Rewind
                speed = -1.5f;
            else // Backspin
                speed = static_cast<float> (-2.2 * (1.0 - shaped));

            readPos += static_cast<double> (speed);
            // Clamp readPos strictly behind writePos
            const double maxAhead = static_cast<double> (writePos) - 2.0;
            if (readPos > maxAhead) readPos = maxAhead;
        }
        else
        {
            returnBlend = std::min (1.0f, returnBlend + crossfadeInc);
            readPos += 1.0;
        }

        const float absSpd = std::abs (speed);
        const float stopAtten = (mode == 0 && triggered && absSpd < 0.02f) ? (absSpd / 0.02f) : 1.0f;
        float wL = readHermite (0, readPos) * faderGain * stopAtten;
        float wR = readHermite (1, readPos) * faderGain * stopAtten;

        if (tone > 0.01f && absSpd < 0.98f)
        {
            const double cutoff = 400.0 + (19000.0 - 400.0) * std::pow (std::clamp (absSpd, 0.02f, 1.0f), 0.6 + tone);
            toneFilterL.setCoefficients (rare::dsp::DoubleBiquad::Type::LowPass, sr, cutoff, 0.707);
            toneFilterR.setCoefficients (rare::dsp::DoubleBiquad::Type::LowPass, sr, cutoff, 0.707);
            wL = toneFilterL.process (wL);
            wR = toneFilterR.process (wR);
        }

        const float effL = inL * returnBlend + wL * (1.0f - returnBlend);
        const float effR = inR * returnBlend + wR * (1.0f - returnBlend);

        chL[i] = (inL * (1.0f - mix) + effL * mix) * outGain;
        if (chR) chR[i] = (inR * (1.0f - mix) + effR * mix) * outGain;

        writePos = (writePos + 1) & ringMask;
        lastSpd = triggered ? speed : 1.0f;
    }

    currentSpeed.store (lastSpd, std::memory_order_relaxed);
}

void RareStopProcessor::setCurrentProgram (int index)
{
    currentProgram = std::clamp (index, 0, getNumPrograms() - 1);
    auto setP = [this] (const char* id, float val) {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (val));
    };
    if (currentProgram == 0) { setP ("mode", 0); setP ("stopMs", 550); setP ("curve", 2); }
    else if (currentProgram == 1) { setP ("mode", 2); setP ("scratchPattern", 0); }
    else if (currentProgram == 2) { setP ("mode", 4); setP ("stopMs", 700); }
    else { setP ("mode", 1); setP ("startMs", 400); }
}

const juce::String RareStopProcessor::getProgramName (int index)
{
    static const char* names[] = { "Classic Tape Stop", "Baby Scratch", "DJ Backspin", "Spin-Up Intro" };
    return names[std::clamp (index, 0, 3)];
}

void RareStopProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("themeId", themeId.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void RareStopProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (auto vt = juce::ValueTree::fromXml (*xml); vt.isValid())
        {
            themeId.store (static_cast<int> (vt.getProperty ("themeId", 0)));
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* RareStopProcessor::createEditor() { return new RareStopEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RareStopProcessor(); }
