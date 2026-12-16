#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <dsp/RareDspCore.h>
#include <array>
#include <atomic>

class RareCrunchProcessor : public juce::AudioProcessor
{
public:
    RareCrunchProcessor();
    ~RareCrunchProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Rare Crunch"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 4; }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    std::atomic<int> themeId { 0 };
    std::array<std::atomic<float>, 128> scopeSamples {};

private:
    double sr = 48000.0;
    int currentProgram = 0;
    rare::dsp::SeededRng rng;
    rare::dsp::DoubleBiquad preFilterL, preFilterR, postFilterL, postFilterR;
    float holdL = 0.0f, holdR = 0.0f;
    double holdPhase = 0.0;
    int scopeWriteIdx = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareCrunchProcessor)
};
