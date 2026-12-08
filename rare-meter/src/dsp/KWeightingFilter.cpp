#include "KWeightingFilter.h"
#include <cmath>
#include <numbers>

namespace rare::dsp
{

void KWeightingFilter::computeCoefficients (double sampleRate,
                                            BiquadCoeffs& outStage1,
                                            BiquadCoeffs& outStage2) noexcept
{
    const double fs = (sampleRate > 1000.0) ? sampleRate : 48000.0;

    // Stage 1: ITU-R BS.1770-4 acoustic high-shelf pre-filter
    constexpr double f0_1 = 1681.974450955533;
    constexpr double G_1  = 3.999843853973347;
    constexpr double Q_1  = 0.7071752369554196;

    const double K1 = std::tan (std::numbers::pi * f0_1 / fs);
    const double Vh = std::pow (10.0, G_1 / 20.0);
    const double Vb = std::pow (Vh, 0.4996667741545416);
    const double a0_1 = 1.0 + K1 / Q_1 + K1 * K1;

    outStage1.b0 = (Vh + Vb * K1 / Q_1 + K1 * K1) / a0_1;
    outStage1.b1 = 2.0 * (K1 * K1 - Vh) / a0_1;
    outStage1.b2 = (Vh - Vb * K1 / Q_1 + K1 * K1) / a0_1;
    outStage1.a1 = 2.0 * (K1 * K1 - 1.0) / a0_1;
    outStage1.a2 = (1.0 - K1 / Q_1 + K1 * K1) / a0_1;

    // Stage 2: Revised Low-frequency B-weighting (RLB) high-pass filter
    constexpr double f0_2 = 38.13547087602444;
    constexpr double Q_2  = 0.5003270373238773;

    const double K2 = std::tan (std::numbers::pi * f0_2 / fs);
    const double a0_2 = 1.0 + K2 / Q_2 + K2 * K2;

    outStage2.b0 = 1.0;
    outStage2.b1 = -2.0;
    outStage2.b2 = 1.0;
    outStage2.a1 = 2.0 * (K2 * K2 - 1.0) / a0_2;
    outStage2.a2 = (1.0 - K2 / Q_2 + K2 * K2) / a0_2;
}

void KWeightingFilter::prepare (double sampleRate) noexcept
{
    computeCoefficients (sampleRate, stage1, stage2);
    reset();
}

void KWeightingFilter::reset() noexcept
{
    stage1State = {};
    stage2State = {};
}

} // namespace rare::dsp
