#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <dsp/RareDspCore.h>
#include <vector>
#include <atomic>

class RareDuckProcessor : public juce::AudioProcessor
{
public:
    RareDuckProcessor();
    ~RareDuckProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Rare Duck"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.02; }

    int getNumPrograms() override { return 4; }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    static float evaluateCurve (float phase, int preset, float shape) noexcept;

    std::atomic<int> themeId { 0 };
    std::atomic<float> currentPhase { 0.0f };
    std::atomic<float> currentGain { 1.0f };

private:
    double sr = 48000.0;
    int currentProgram = 0;
    double freePhase = 0.0;
    float smoothedGain = 1.0f;
    float env = 0.0f;
    rare::dsp::DoubleBiquad trigFilterL, trigFilterR;
    std::vector<float> lookBufL, lookBufR;
    int lookSize = 1, lookMask = 0, lookWrite = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareDuckProcessor)
};
