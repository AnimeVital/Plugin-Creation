#pragma once

#include <array>
#include <cstddef>

namespace rare::dsp
{

/**
 * ITU-R BS.1770-4 Annex 2 True Peak (dBTP) & Sample Peak meter.
 * Uses a 4x polyphase Kaiser-windowed sinc FIR interpolator (4 phases x 16 taps = 64 taps).
 * Phase 0 is the exact identity sample, guaranteeing True Peak >= Sample Peak always.
 * Completely allocation-free on the audio thread.
 */
class TruePeakMeter
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kOversamplingFactor = 4;
    static constexpr int kTapsPerPhase = 16;

    TruePeakMeter();

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /** Process one audio sample for a single channel, returning its block true-peak linear magnitude. */
    float processSample (int channel, float input) noexcept;

    float getTruePeakLinear (int channel) const noexcept { return maxTruePeak[static_cast<size_t> (channel)]; }
    float getSamplePeakLinear (int channel) const noexcept { return maxSamplePeak[static_cast<size_t> (channel)]; }

    float getMaxTruePeakLinear() const noexcept;
    float getMaxSamplePeakLinear() const noexcept;

    double getMaxTruePeakDbTP() const noexcept;
    double getMaxSamplePeakDbFS() const noexcept;
    double getChannelTruePeakDbTP (int channel) const noexcept;
    double getChannelSamplePeakDbFS (int channel) const noexcept;

    /** Instantaneous (per-call decaying / current block) true peak linear value. */
    float getCurrentTruePeakLinear (int channel) const noexcept { return currentTruePeak[static_cast<size_t> (channel)]; }
    void decayCurrentPeak (double blockDurationSec) noexcept;

    static double linearToDb (double linear) noexcept;

private:
    void buildPolyphaseKernel() noexcept;

    // phases[1..3] are non-trivial interpolators; phase 0 is identity at tap index 7
    std::array<std::array<float, kTapsPerPhase>, kOversamplingFactor> phases {};

    struct ChannelState
    {
        std::array<float, kTapsPerPhase * 2> ring {}; // doubled ring for linear unrolled dot product
        int writePos = 0;
    };

    std::array<ChannelState, kMaxChannels> states {};
    std::array<float, kMaxChannels> maxTruePeak { 0.0f, 0.0f };
    std::array<float, kMaxChannels> maxSamplePeak { 0.0f, 0.0f };
    std::array<float, kMaxChannels> currentTruePeak { 0.0f, 0.0f };
};

} // namespace rare::dsp
