#pragma once

#include "dsp/ComparisonEngine.h"
#include "dsp/LockFreeRingBuffer.h"
#include "dsp/LoudnessEngine.h"
#include "dsp/PlatformModel.h"
#include "dsp/ReferencePlayer.h"
#include "dsp/RetroSfxSynth.h"
#include "dsp/SpectrumAnalyzer.h"
#include "dsp/StereoAnalyzer.h"
#include "ui/DesignTokens.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

struct TimelineAudioEvent
{
    double dawTimeSec = 0.0;
    float minPeak = 0.0f;
    float maxPeak = 0.0f;
    double momentaryLufs = -144.0;
    double shortTermLufs = -144.0;
};

class RareMeterAudioProcessor : public juce::AudioProcessor
{
public:
    RareMeterAudioProcessor();
    ~RareMeterAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- Thread-safe getters & controls for UI and tests ---
    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts; }
    const rare::dsp::PlatformModel& getPlatformModel() const noexcept { return platformModel; }
    rare::dsp::ReferencePlayer& getReferencePlayer() noexcept { return referencePlayer; }
    rare::dsp::SpectrumAnalyzer& getSpectrumAnalyzer() noexcept { return spectrumAnalyzer; }
    rare::dsp::StereoAnalyzer& getStereoAnalyzer() noexcept { return stereoAnalyzer; }

    rare::dsp::LoudnessSnapshot getLatestLoudnessSnapshot() const noexcept { return loudnessBox.read(); }
    rare::dsp::StereoSnapshot getLatestStereoSnapshot() const noexcept { return stereoBox.read(); }

    size_t popTimelineEvents (TimelineAudioEvent* dest, size_t maxCount) noexcept
    {
        return timelineFifo.popBatch (dest, maxCount);
    }

    void requestMeterReset() noexcept { pendingReset.store (true, std::memory_order_release); }
    uint32_t getResetEpoch() const noexcept { return resetEpoch.load (std::memory_order_acquire); }

    // Parameter & UI preference accessors
    void setListenReference (bool listenRef);
    bool getListenReference() const noexcept;

    void setLevelMatchEnabled (bool enabled);
    bool getLevelMatchEnabled() const noexcept;

    void setLevelMatchMode (rare::dsp::LevelMatchMode mode) noexcept;
    rare::dsp::LevelMatchMode getLevelMatchMode() const noexcept;

    void setPlatformIndex (int platformIndex); // -1 = Off, 0..N-1 = platforms.json index
    int getPlatformIndex() const noexcept;

    void setAutoResetOnSongStart (bool enabled);
    bool getAutoResetOnSongStart() const noexcept;

    void setTheme (rare::ui::ThemeId theme, bool crtEnabled) noexcept;
    rare::ui::ThemeId getTheme() const noexcept;
    bool getCrtGlowEnabled() const noexcept;

    void setEightBitPalette (rare::ui::EightBitPalette palette) noexcept;
    rare::ui::EightBitPalette getEightBitPalette() const noexcept;

    void setRetroSfxEnabled (bool enabled) noexcept;
    bool getRetroSfxEnabled() const noexcept;
    void triggerRetroSfx (rare::dsp::RetroSfxId sfx) noexcept;

    void setLayoutPreset (rare::ui::LayoutPreset preset) noexcept;
    rare::ui::LayoutPreset getLayoutPreset() const noexcept;

    void setSpectrumConfig (const rare::dsp::SpectrumConfig& cfg) noexcept;
    rare::dsp::SpectrumConfig getSpectrumConfig() const noexcept;

    double getLastDawTimeSec() const noexcept { return lastDawTimeSec.load (std::memory_order_relaxed); }
    bool getLastIsPlaying() const noexcept { return lastIsPlaying.load (std::memory_order_relaxed); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float>* abParam = nullptr;
    std::atomic<float>* levelMatchParam = nullptr;
    std::atomic<float>* platformParam = nullptr;
    std::atomic<float>* autoResetParam = nullptr;

    // DSP engines
    rare::dsp::LoudnessEngine loudnessEngine;
    rare::dsp::StereoAnalyzer stereoAnalyzer;
    rare::dsp::SpectrumAnalyzer spectrumAnalyzer;
    rare::dsp::PlatformModel platformModel;
    rare::dsp::ReferencePlayer referencePlayer;
    rare::dsp::RetroSfxSynth retroSfx;

    // Lock-free audio -> UI transport
    rare::dsp::SeqlockBox<rare::dsp::LoudnessSnapshot> loudnessBox;
    rare::dsp::SeqlockBox<rare::dsp::StereoSnapshot> stereoBox;
    rare::dsp::LockFreeSpscQueue<TimelineAudioEvent, 1024> timelineFifo;

    // Audio-thread only state
    double currentSampleRate = 48000.0;
    double standaloneClockSec = 0.0;
    bool prevHostPlaying = false;
    float previewSmoothedGain = 1.0f;
    float previewGainSmoothCoeff = 0.002f;
    bool previewGainEngaged = false;

    double timelineBucketAccumSec = 0.0;
    float timelineBucketMin = 0.0f;
    float timelineBucketMax = 0.0f;
    bool timelineBucketHasData = false;

    // Atomic flags & UI preferences (saved in state)
    std::atomic<bool> pendingReset { false };
    std::atomic<uint32_t> resetEpoch { 0 };
    std::atomic<double> lastDawTimeSec { 0.0 };
    std::atomic<bool> lastIsPlaying { false };

    std::atomic<int> levelMatchMode { 0 };
    std::atomic<int> themeId { 0 };
    std::atomic<int> eightBitPalette { 0 };
    std::atomic<bool> crtGlowEnabled { true };
    std::atomic<bool> retroSfxEnabled { true };
    std::atomic<int> layoutPreset { 0 };

    // Spectrum config atomics
    std::atomic<int> specFftOrder { 12 };
    std::atomic<int> specSmoothing { 2 };
    std::atomic<double> specTilt { 3.0 };
    std::atomic<int> specChannelMode { 0 };
    std::atomic<bool> specAverageMode { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareMeterAudioProcessor)
};
