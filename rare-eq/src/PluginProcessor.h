#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <dsp/RareDspCore.h>
#include <array>
#include <atomic>

class RareEqProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kNumBands = 8;

    RareEqProcessor();
    ~RareEqProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Rare EQ"; }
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

    double evaluateCombinedMagnitudeDb (double freqHz) const noexcept;
    double getSampleRateHz() const noexcept { return sr; }

    std::atomic<int> themeId { 0 };
    std::array<std::atomic<float>, 64> spectrumBins {};

private:
    static rare::dsp::DoubleBiquad::Type mapType (int idx) noexcept;

    double sr = 48000.0;
    int currentProgram = 0;
    std::array<rare::dsp::DoubleBiquad, kNumBands> filtersL, filtersR;

    // Lightweight FFT for live spectrum background
    juce::dsp::FFT fft { 10 }; // 1024-point
    std::array<float, 1024> fftFifo {};
    std::array<float, 2048> fftWork {};
    int fftIdx = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareEqProcessor)
};
