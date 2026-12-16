#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <dsp/RareDspCore.h>
#include <vector>
#include <atomic>

class RareStopProcessor : public juce::AudioProcessor
{
public:
    RareStopProcessor();
    ~RareStopProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Rare Stop"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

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
    std::atomic<float> currentSpeed { 1.0f };

private:
    float readHermite (int ch, double readPos) const noexcept;

    double sr = 48000.0;
    int currentProgram = 0;
    int ringSize = 1;
    int ringMask = 0;
    int writePos = 0;
    std::vector<float> ringL, ringR;

    double readPos = 0.0;
    double effectProgress = 0.0;
    float returnBlend = 1.0f; // 1 = live, 0 = effect
    bool wasTriggered = false;
    bool midiHeld = false;
    rare::dsp::DoubleBiquad toneFilterL, toneFilterR;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareStopProcessor)
};
