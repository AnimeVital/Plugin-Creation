#pragma once

#include "LockFreeRingBuffer.h"
#include "StereoAnalyzer.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

namespace rare::dsp
{

enum class SpectrumChannelMode : int
{
    Stereo = 0,
    Mid    = 1,
    Side   = 2,
    Left   = 3,
    Right  = 4
};

enum class SpectrumSmoothing : int
{
    None         = 0,
    SixthOctave  = 1,
    ThirdOctave  = 2
};

struct SpectrumConfig
{
    int fftOrder = 12; // 11=2048, 12=4096, 13=8192, 14=16384
    SpectrumSmoothing smoothing = SpectrumSmoothing::ThirdOctave;
    double slopeTiltDbPerOct = 3.0; // 0.0, 3.0, or 4.5 dB/oct anchored at 1 kHz
    SpectrumChannelMode channelMode = SpectrumChannelMode::Stereo;
    bool averageMode = false;
};

/**
 * High-resolution FFT Spectrum Analyzer & Spectrogram engine.
 * - Audio thread ONLY copies stereo samples into a lock-free SPSC FIFO (zero FFT cost on audio thread).
 * - UI/analysis thread pulls samples, runs windowed FFT, log-frequency resampling,
 *   1/3 or 1/6 octave smoothing, slope tilt, peak hold, average mode, and spectrogram history.
 */
class SpectrumAnalyzer
{
public:
    static constexpr int kNumDisplayBins = 256;
    static constexpr double kMinFreqHz = 20.0;
    static constexpr double kMaxFreqHz = 20000.0;
    static constexpr int kSpectrogramRows = 96;

    SpectrumAnalyzer();

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /** Audio-thread safe: zero allocations, zero locks. */
    void pushAudioBlock (const float* const* channelData, int numChannels, int numSamples) noexcept;

    /** UI/analysis thread: drains FIFO and recomputes display curves. Returns true if updated. */
    bool processPendingOnUiThread (const SpectrumConfig& config);

    void resetPeakHold() noexcept;
    void resetAverage() noexcept;

    const std::array<float, kNumDisplayBins>& getCurrentDb() const noexcept { return currentDb; }
    const std::array<float, kNumDisplayBins>& getPeakHoldDb() const noexcept { return peakHoldDb; }
    const std::array<float, kNumDisplayBins>& getAverageDb() const noexcept { return averageDb; }
    const std::array<float, kNumDisplayBins>& getFrequenciesHz() const noexcept { return binFreqsHz; }

    /** Spectrogram circular buffer access (row 0 = newest). */
    const std::array<float, kNumDisplayBins>& getSpectrogramRow (int ageIndex) const noexcept;
    int getSpectrogramValidRows() const noexcept { return spectrogramValidRows; }

    /**
     * Pure static utility for offline analysis (e.g. reference tracks & unit tests).
     * Computes a log-spaced spectrum curve (in dBFS with tilt & smoothing applied) from stereo buffers.
     */
    static void computeStaticSpectrum (const float* left,
                                       const float* right,
                                       int numSamples,
                                       double sampleRate,
                                       const SpectrumConfig& config,
                                       std::array<float, kNumDisplayBins>& outDb);

    static float binIndexToFrequency (int index) noexcept;
    static int frequencyToBinIndex (double freqHz) noexcept;

private:
    static constexpr int kMaxFftOrder = 14;
    static constexpr int kMaxFftSize = 1 << kMaxFftOrder; // 16384

    void rebuildFftIfNeeded (int fftOrder);
    void computeFromRing (const SpectrumConfig& config);

    struct Storage
    {
        LockFreeSpscQueue<StereoPair, 32768> audioFifo {};
        std::array<float, kMaxFftSize> ringLeft {};
        std::array<float, kMaxFftSize> ringRight {};
        std::array<std::array<float, kNumDisplayBins>, kSpectrogramRows> spectrogram {};
    };

    double sampleRate = 48000.0;
    std::unique_ptr<Storage> storage;

    int ringWritePos = 0;
    int samplesAvailable = 0;

    int currentFftOrder = 12;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> fftBuffer;
    std::vector<float> window;

    std::array<float, kNumDisplayBins> binFreqsHz {};
    std::array<float, kNumDisplayBins> currentDb {};
    std::array<float, kNumDisplayBins> peakHoldDb {};
    std::array<float, kNumDisplayBins> averageDb {};
    uint64_t averageFrames = 0;

    int spectrogramHead = 0;
    int spectrogramValidRows = 0;
};

} // namespace rare::dsp
