#pragma once

#include "LockFreeRingBuffer.h"
#include <array>

namespace rare::dsp
{

struct StereoPair
{
    float left = 0.0f;
    float right = 0.0f;
};

struct StereoSnapshot
{
    double correlation = 0.0;        // -1.0 (out of phase) to +1.0 (mono)
    double balance = 0.0;            // -1.0 (hard L) to +1.0 (hard R)
    double balanceDb = 0.0;          // R_dB - L_dB
    double overallWidth = 0.0;       // 0.0 (mono) to 1.0 (pure side)

    // 4 frequency bands: [0]=Low (<120Hz), [1]=Low-Mid (120-500Hz), [2]=High-Mid (500-2500Hz), [3]=High (>2500Hz)
    std::array<double, 4> bandWidth { 0.0, 0.0, 0.0, 0.0 };
    std::array<double, 4> bandCorrelation { 1.0, 1.0, 1.0, 1.0 };
    std::array<double, 4> bandLevelDb { -144.0, -144.0, -144.0, -144.0 };

    bool lowEndMonoWarning = false;  // true when < 120 Hz is wide or out-of-phase above noise floor
    bool signalActive = false;
};

/**
 * Real-time stereo imaging analyzer:
 * - Phase correlation (-1..+1)
 * - L/R balance
 * - 4-band Linkwitz-Riley (LR4) stereo width & correlation (120 Hz, 500 Hz, 2500 Hz)
 * - Low-end (< 120 Hz) mono-compatibility warning
 * - Lock-free vectorscope / goniometer sample FIFO
 */
class StereoAnalyzer
{
public:
    static constexpr int kNumBands = 4;
    static constexpr std::array<double, 3> kCrossoverHz { 120.0, 500.0, 2500.0 };

    StereoAnalyzer();

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /** Audio-thread safe: zero allocations, zero locks. */
    void process (const float* const* channelData, int numChannels, int numSamples) noexcept;

    StereoSnapshot getSnapshot() const noexcept;

    /** Pull recent L/R pairs on the UI thread for goniometer / polar vectorscope drawing. */
    size_t popScopeSamples (StereoPair* dest, size_t maxCount) noexcept
    {
        return scopeFifo.popBatch (dest, maxCount);
    }

private:
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        void reset() noexcept { z1 = 0.0; z2 = 0.0; }
        inline double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    // Linkwitz-Riley 4th-order = two cascaded 2nd-order Butterworth filters (Q = 1/sqrt(2))
    struct LR4Pair
    {
        Biquad lp1, lp2;
        Biquad hp1, hp2;

        void setCutoff (double freqHz, double sampleRate) noexcept;
        void reset() noexcept;
        inline void split (double in, double& outLow, double& outHigh) noexcept
        {
            outLow  = lp2.process (lp1.process (in));
            outHigh = hp2.process (hp1.process (in));
        }
    };

    struct BandStats
    {
        double sumLL = 0.0;
        double sumRR = 0.0;
        double sumLR = 0.0;
        double sumMM = 0.0;
        double sumSS = 0.0;
    };

    double sampleRate = 48000.0;
    double alpha = 0.001; // ~300 ms exponential smoothing per sample

    // Overall broadband accumulators
    double sumLL = 0.0;
    double sumRR = 0.0;
    double sumLR = 0.0;
    double sumMM = 0.0;
    double sumSS = 0.0;

    // Per-channel 3-way split (cascaded into 4 bands: <120, 120-500, 500-2500, >2500)
    std::array<LR4Pair, 2> xoverLow {};   // 120 Hz
    std::array<LR4Pair, 2> xoverMid {};   // 500 Hz
    std::array<LR4Pair, 2> xoverHigh {};  // 2500 Hz
    std::array<BandStats, kNumBands> bands {};

    int scopeDecimCounter = 0;
    int scopeDecimFactor = 1;
    LockFreeSpscQueue<StereoPair, 4096> scopeFifo {};
};

} // namespace rare::dsp
