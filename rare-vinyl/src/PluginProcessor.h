#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <dsp/RareDspCore.h>
#include <dsp/ModulatedDelay.h>
#include <atomic>

class RareVinylProcessor : public juce::AudioProcessor
{
public:
    RareVinylProcessor();
    ~RareVinylProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Rare Vinyl"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override { return 5; }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    void regenerateSeed();
    uint64_t getSeed() const noexcept { return seed.load (std::memory_order_relaxed); }

    std::atomic<int> themeId { 0 };
    std::atomic<float> cracklePulse { 0.0f };
    std::atomic<bool> isPlayingAudio { false };

private:
    double sr = 48000.0;
    std::atomic<uint64_t> seed { 0x8B17A4F2C19E3D01ULL };
    rare::dsp::SeededRng rngL, rngR;
    rare::dsp::ModulatedDelay modDelay;
    rare::dsp::DoubleBiquad hissFilterL, hissFilterR;
    rare::dsp::DoubleBiquad crackleFilterL, crackleFilterR;
    rare::dsp::DoubleBiquad rumbleLpL, rumbleLpR;
    rare::dsp::DcBlocker dcL, dcR;

    float crackleEnvL = 0.0f, crackleEnvR = 0.0f;
    float crackleSignL = 1.0f, crackleSignR = 1.0f;
    double platterPhase = 0.0;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareVinylProcessor)
};
