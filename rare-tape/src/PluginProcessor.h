#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <dsp/RareDspCore.h>
#include <dsp/ModulatedDelay.h>
#include <atomic>

class RareTapeProcessor : public juce::AudioProcessor
{
public:
    RareTapeProcessor();
    ~RareTapeProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Rare Tape"; }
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
    std::atomic<float> heatLevel { 0.0f };

private:
    float saturateADAA (float x, float bias, float& prevX, float& prevF) const noexcept;

    double sr = 48000.0;
    int currentProgram = 0;
    rare::dsp::ModulatedDelay modDelay;
    rare::dsp::DoubleBiquad preEmphL, preEmphR, deEmphL, deEmphR;
    rare::dsp::DoubleBiquad headBumpL, headBumpR, highsL, highsR;
    rare::dsp::DcBlocker dcL, dcR;
    float adaaPrevXL = 0.0f, adaaPrevFL = 0.0f;
    float adaaPrevXR = 0.0f, adaaPrevFR = 0.0f;
    std::unique_ptr<juce::dsp::Oversampling<float>> os2x, os4x;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareTapeProcessor)
};
