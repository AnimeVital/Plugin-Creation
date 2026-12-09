#pragma once

#include "LoudnessEngine.h"
#include "SpectrumAnalyzer.h"
#include "StereoAnalyzer.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace rare::dsp
{

struct WaveformPeak
{
    float minVal = 0.0f;
    float maxVal = 0.0f;
};

struct TimedRefFrame
{
    double timeSec = 0.0;
    double momentaryLufs = -144.0;
    double shortTermLufs = -144.0;
    double correlation = 1.0;
    std::array<double, 4> bandWidth { 0.0, 0.0, 0.0, 0.0 };
    // Stored at 0 dB/oct tilt (1/6 octave smoothed) so any UI tilt can be applied live
    std::array<float, SpectrumAnalyzer::kNumDisplayBins> spectrumDb {};
};

struct ReferenceTrackData
{
    std::string filePath;
    std::string displayName;
    double sampleRate = 48000.0;
    double durationSec = 0.0;
    juce::AudioBuffer<float> audio; // always 2 channels (stereo)

    double integratedLufs = -144.0;
    double loudnessRangeLu = 0.0;
    double truePeakDbTP = -144.0;
    double samplePeakDbFS = -144.0;
    bool hasIntegrated = false;

    static constexpr double kWaveformBucketsPerSec = 40.0;
    static constexpr double kFrameIntervalSec = 0.25;

    std::vector<WaveformPeak> waveform;
    std::vector<TimedRefFrame> frames;
    std::array<float, SpectrumAnalyzer::kNumDisplayBins> averageSpectrumDb {};
    std::array<double, 4> averageBandWidth { 0.0, 0.0, 0.0, 0.0 };

    /** Find the TimedRefFrame closest to refTimeSec (clamped to track range). */
    const TimedRefFrame* getFrameAtTime (double refTimeSec) const noexcept;
};

enum class LevelMatchMode : int
{
    Integrated = 0,
    ShortTermLive = 1
};

/**
 * Multi-slot (up to 4 slots) playhead-synced reference track player & background analyzer.
 *
 * Audio-thread guarantees:
 * - Zero allocations, zero mutex locks, zero file I/O.
 * - Uses atomic raw pointer publication + message-thread deferred retirement for track swaps.
 * - Click-free ~15 ms cosine crossfade between Mix (A) and Reference (B).
 */
class ReferencePlayer
{
public:
    static constexpr int kMaxSlots = 4;

    ReferencePlayer();
    ~ReferencePlayer();

    void prepare (double hostSampleRate) noexcept;
    void resetCrossfade() noexcept;

    /** Load & analyze an audio file asynchronously into the given slot (0..3). */
    void loadFileAsync (int slotIndex, const juce::File& file);

    /** Synchronous helper primarily for unit tests (loads & analyzes directly on caller thread). */
    bool loadFromBufferSync (int slotIndex,
                             const juce::AudioBuffer<float>& stereoBuffer,
                             double bufferSampleRate,
                             const std::string& displayName = "Test Reference",
                             const std::string& filePath = {});

    void clearSlot (int slotIndex);

    void setActiveSlot (int slotIndex) noexcept;
    int getActiveSlot() const noexcept { return activeSlot.load (std::memory_order_relaxed); }

    void setOffsetSeconds (int slotIndex, double offsetSec) noexcept;
    double getOffsetSeconds (int slotIndex) const noexcept;

    void setMixDropMarker (int slotIndex, double mixSec) noexcept;
    void setRefDropMarker (int slotIndex, double refSec) noexcept;
    double getMixDropMarker (int slotIndex) const noexcept;
    double getRefDropMarker (int slotIndex) const noexcept;
    void alignDrops (int slotIndex) noexcept;

    bool isSlotLoading (int slotIndex) const noexcept;
    bool isSlotLoaded (int slotIndex) const noexcept;
    std::string getSlotError (int slotIndex) const;

    /** Message-thread safe access to active or indexed track data (returns shared_ptr keeping data alive). */
    std::shared_ptr<const ReferenceTrackData> getSlotData (int slotIndex) const;
    std::shared_ptr<const ReferenceTrackData> getActiveData() const { return getSlotData (getActiveSlot()); }

    /**
     * Call periodically on the message thread (e.g. UI timer) to reclaim retired track buffers
     * after the audio thread has finished any in-flight reads.
     */
    void collectGarbageOnMessageThread();

    /**
     * Compute the level-match gain (in dB) that would be applied to the active reference.
     */
    double computeLevelMatchGainDb (double mixIntegratedLufs,
                                    bool mixHasIntegrated,
                                    double mixShortTermLufs,
                                    LevelMatchMode mode,
                                    bool levelMatchEnabled) const noexcept;

    /**
     * Audio-thread processing: mixes between DAW mix (buffer in-place) and playhead-synced reference.
     * Returns true if buffer was modified; returns false (leaving buffer bit-identical!)
     * when listening to Mix (listenReference == false) and crossfade has settled to 0.
     */
    bool processAudio (juce::AudioBuffer<float>& buffer,
                       double dawTimeSec,
                       bool hostIsPlaying,
                       bool listenReference,
                       double targetGainLinear) noexcept;

    bool isCrossfadingToRef() const noexcept { return crossfadePos > 0.0f; }

    /** Pure offline analysis helper (also used by background thread & unit tests). */
    static std::shared_ptr<ReferenceTrackData> analyzeBuffer (juce::AudioBuffer<float> stereoAudio,
                                                              double sourceSampleRate,
                                                              const std::string& displayName,
                                                              const std::string& filePath);

private:
    struct SlotState
    {
        std::atomic<const ReferenceTrackData*> audioPtr { nullptr };
        std::atomic<double> offsetSec { 0.0 };
        std::atomic<double> mixDropSec { -1.0 };
        std::atomic<double> refDropSec { -1.0 };
        std::atomic<bool> loading { false };
        std::atomic<uint64_t> loadGeneration { 0 };

        mutable std::mutex metaMutex;
        std::shared_ptr<const ReferenceTrackData> ownedData;
        std::string lastError;
    };

    struct RetiredTrack
    {
        std::shared_ptr<const ReferenceTrackData> data;
        int64_t retireTimestampMs = 0;
    };

    void publishSlotData (int slotIndex, std::shared_ptr<const ReferenceTrackData> newData);

    std::array<SlotState, kMaxSlots> slots {};
    std::atomic<int> activeSlot { 0 };

    // Deferred reclamation list (touched ONLY on message/worker threads under retireMutex)
    std::mutex retireMutex;
    std::vector<RetiredTrack> retiredTracks;

    juce::ThreadPool loaderPool { 2 };

    // Audio-thread only state
    double hostSampleRate = 48000.0;
    float crossfadePos = 0.0f;     // 0.0 = 100% Mix (A), 1.0 = 100% Ref (B)
    float crossfadeStep = 0.0014f; // ~15 ms at 48 kHz
    float smoothedRefGain = 1.0f;
    float gainSmoothCoeff = 0.002f;
};

} // namespace rare::dsp
