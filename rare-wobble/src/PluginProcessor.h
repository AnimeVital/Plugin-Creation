#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <dsp/ModulatedDelay.h>
#include <array>
#include <atomic>

class RareWobbleProcessor : public juce::AudioProcessor
{
public:
    RareWobbleProcessor();
    ~RareWobbleProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Rare Wobble"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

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
    std::array<std::atomic<float>, 64> traceL {}, traceR {};

private:
    double sr = 48000.0;
    int currentProgram = 0;
    rare::dsp::ModulatedDelay modDelay;
    int traceWrite = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareWobbleProcessor)
};
