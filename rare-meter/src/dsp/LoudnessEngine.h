#pragma once

#include "KWeightingFilter.h"
#include "TruePeakMeter.h"
#include <array>
#include <cstdint>
#include <vector>

namespace rare::dsp
{

/**
 * Snapshot of all loudness & dynamics metrics produced by LoudnessEngine.
 * Trivially copyable for lock-free transfer to UI / timeline history.
 */
struct LoudnessSnapshot
{
    double momentaryLufs = -144.0;
    double shortTermLufs = -144.0;
    double integratedLufs = -144.0;
    double loudnessRangeLu = 0.0;

    double maxMomentaryLufs = -144.0;
    double maxShortTermLufs = -144.0;

    double truePeakMaxDbTP = -144.0;
    double samplePeakMaxDbFS = -144.0;
    double truePeakLeftDbTP = -144.0;
    double truePeakRightDbTP = -144.0;
    double currentTruePeakLeftDbTP = -144.0;
    double currentTruePeakRightDbTP = -144.0;

    double plrDb = 0.0; // Peak-to-Loudness Ratio = TruePeakMax - Integrated
    double psrDb = 0.0; // Peak-to-Short-Term Ratio = ShortTermTruePeak(3s) - ShortTerm

    double timelineSec = 0.0;
    bool isPlaying = false;
    bool hasIntegrated = false;
    bool hasLra = false;
};

/**
 * ITU-R BS.1770-4 / EBU R128 / EBU Tech 3341 & 3342 Loudness Engine.
 *
 * Key real-time design properties:
 * - ZERO heap allocations, locks, or I/O during processBlock().
 * - Fixed-memory 0.01 LU resolution histograms (-70.00 to +30.00 LUFS, 10,000 bins)
 *   for exact two-stage relative gating (-10 LU for Integrated, -20 LU for LRA)
 *   and exact 10th/95th percentiles for LRA, even over 24+ hour sessions.
 * - Exact 100 ms hop blocks (with fractional sample accumulator so 44.1k/48k/96k/192k
 *   have zero drift) for BS.1770-4 Integrated (400 ms) and EBU Tech 3342 LRA (3000 ms).
 * - Smooth 10 ms sub-blocks (40 x 10 ms = 400 ms, 300 x 10 ms = 3000 ms) for silky
 *   real-time Momentary, Short-Term, and PSR readouts.
 */
class LoudnessEngine
{
public:
    static constexpr double kSilenceLufs = -144.0;
    static constexpr double kAbsoluteGateLufs = -70.0;
    static constexpr double kIntegratedRelativeGateLu = -10.0;
    static constexpr double kLraRelativeGateLu = -20.0;

    LoudnessEngine();

    void prepare (double sampleRate, int numChannels) noexcept;
    void reset() noexcept;

    /**
     * Process an arbitrary audio block (1 or 2 channels, any size including 1 or variable).
     * Audio-thread safe: zero allocations, zero locks.
     */
    void process (const float* const* channelData, int numChannels, int numSamples) noexcept;

    /** Recompute and return the latest snapshot (fast, allocation-free). */
    LoudnessSnapshot getSnapshot (double timelineSec = 0.0, bool isPlaying = false) const noexcept;

    double getMomentaryLufs() const noexcept { return currentMomentaryLufs; }
    double getShortTermLufs() const noexcept { return currentShortTermLufs; }
    double getIntegratedLufs() const noexcept { return currentIntegratedLufs; }
    double getLoudnessRangeLu() const noexcept { return currentLraLu; }
    double getMaxMomentaryLufs() const noexcept { return maxMomentaryLufs; }
    double getMaxShortTermLufs() const noexcept { return maxShortTermLufs; }
    double getTruePeakMaxDbTP() const noexcept { return truePeakMeter.getMaxTruePeakDbTP(); }
    double getSamplePeakMaxDbFS() const noexcept { return truePeakMeter.getMaxSamplePeakDbFS(); }
    double getPlrDb() const noexcept;
    double getPsrDb() const noexcept;

    static double energyToLufs (double weightedMeanSquare) noexcept;

private:
    static constexpr int kSubBlocksPerMomentary = 40;   // 40 x 10 ms = 400 ms
    static constexpr int kSubBlocksPerShortTerm = 300;  // 300 x 10 ms = 3000 ms
    static constexpr int kSubBlocksPerHop       = 10;   // 10 x 10 ms = 100 ms hop (75% overlap for 400 ms)

    // Histogram: [-70.00, +30.00) LUFS at 0.01 LU resolution -> 10,000 bins
    static constexpr double kHistMinLufs = -70.0;
    static constexpr double kHistMaxLufs = 30.0;
    static constexpr double kHistBinWidth = 0.01;
    static constexpr size_t kHistNumBins = 10000;

    void finalizeSubBlock() noexcept;
    void recordIntegratedBlock (double blockMeanSquare) noexcept;
    void recordLraBlock (double blockMeanSquare) noexcept;
    void recomputeIntegrated() noexcept;
    void recomputeLra() noexcept;
    static size_t lufsToBin (double lufs) noexcept;
    static double binToLufsCenter (size_t bin) noexcept;

    KWeightingFilter kWeight {};
    TruePeakMeter truePeakMeter {};

    double sampleRate = 48000.0;
    int activeChannels = 2;

    // Fractional sample accumulator for exact 10 ms sub-blocks at any sample rate
    double samplesPerSubBlock = 480.0;
    double subBlockSampleCursor = 0.0;
    int subBlockSampleCount = 0;
    double subBlockEnergyAcc = 0.0;
    float subBlockMaxTruePeak = 0.0f;

    // Ring buffers of 10 ms sub-blocks (300 entries = 3.0 s)
    std::array<double, kSubBlocksPerShortTerm> subBlockMeanSq {};
    std::array<float, kSubBlocksPerShortTerm> subBlockTruePeak {};
    int subBlockWritePos = 0;
    int totalSubBlocksCompleted = 0;
    int subBlocksSinceLastHop = 0;

    // Running sums for O(1) momentary & short-term computation
    double momentaryEnergySum = 0.0;
    double shortTermEnergySum = 0.0;

    // Integrated loudness histogram (400 ms blocks, 100 ms hop) — allocated once in constructor
    std::vector<uint64_t> intHistCounts;
    std::vector<double> intHistEnergySum;
    uint64_t intTotalGatedAbsCount = 0;
    double intTotalGatedAbsEnergy = 0.0;

    // LRA histogram (3000 ms blocks, 100 ms hop) — allocated once in constructor
    std::vector<uint64_t> lraHistCounts;
    std::vector<double> lraHistEnergySum;
    uint64_t lraTotalGatedAbsCount = 0;
    double lraTotalGatedAbsEnergy = 0.0;

    // Cached readouts
    double currentMomentaryLufs = kSilenceLufs;
    double currentShortTermLufs = kSilenceLufs;
    double currentIntegratedLufs = kSilenceLufs;
    double currentLraLu = 0.0;
    double maxMomentaryLufs = kSilenceLufs;
    double maxShortTermLufs = kSilenceLufs;
    double currentShortTermTruePeakDbTP = kSilenceLufs;
    bool hasIntegrated = false;
    bool hasLra = false;
};

} // namespace rare::dsp
