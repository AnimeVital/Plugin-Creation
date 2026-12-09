#pragma once

#include <array>
#include <cstddef>

namespace rare::dsp
{

/**
 * Exact ITU-R BS.1770-4 K-weighting biquad filter cascade:
 *   Stage 1: High-shelf pre-filter (+4 dB acoustic head-effect shelf)
 *   Stage 2: Revised Low-frequency B-weighting (RLB) 2nd-order high-pass
 *
 * Uses exact analytical bilinear transform coefficients that match ITU-R BS.1770-4
 * Table 1 & Table 2 at 48 kHz to machine precision (< 1e-15) and remain exact
 * across 44.1 kHz - 192 kHz.
 */
class KWeightingFilter
{
public:
    struct BiquadCoeffs
    {
        double b0 = 1.0;
        double b1 = 0.0;
        double b2 = 0.0;
        double a1 = 0.0;
        double a2 = 0.0;
    };

    KWeightingFilter() = default;

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    inline double processSample (int channel, double input) noexcept
    {
        auto& s1 = stage1State[static_cast<size_t> (channel)];
        const double y1 = stage1.b0 * input + s1.z1;
        s1.z1 = stage1.b1 * input - stage1.a1 * y1 + s1.z2;
        s1.z2 = stage1.b2 * input - stage1.a2 * y1;

        auto& s2 = stage2State[static_cast<size_t> (channel)];
        const double y2 = stage2.b0 * y1 + s2.z1;
        s2.z1 = stage2.b1 * y1 - stage2.a1 * y2 + s2.z2;
        s2.z2 = stage2.b2 * y1 - stage2.a2 * y2;

        return y2;
    }

    const BiquadCoeffs& getStage1Coeffs() const noexcept { return stage1; }
    const BiquadCoeffs& getStage2Coeffs() const noexcept { return stage2; }

    static void computeCoefficients (double sampleRate,
                                     BiquadCoeffs& outStage1,
                                     BiquadCoeffs& outStage2) noexcept;

private:
    struct BiquadState
    {
        double z1 = 0.0;
        double z2 = 0.0;
    };

    static constexpr int kMaxChannels = 2;

    BiquadCoeffs stage1 {};
    BiquadCoeffs stage2 {};
    std::array<BiquadState, kMaxChannels> stage1State {};
    std::array<BiquadState, kMaxChannels> stage2State {};
};

} // namespace rare::dsp
