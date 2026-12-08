#include "StereoAnalyzer.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace rare::dsp
{

void StereoAnalyzer::LR4Pair::setCutoff (double freqHz, double fs) noexcept
{
    const double clampedFreq = std::clamp (freqHz, 10.0, fs * 0.45);
    const double K = std::tan (std::numbers::pi * clampedFreq / fs);
    const double sqrt2 = std::numbers::sqrt2;
    const double norm = 1.0 / (1.0 + sqrt2 * K + K * K);

    // 2nd-order Butterworth LP
    Biquad lp;
    lp.b0 = K * K * norm;
    lp.b1 = 2.0 * lp.b0;
    lp.b2 = lp.b0;
    lp.a1 = 2.0 * (K * K - 1.0) * norm;
    lp.a2 = (1.0 - sqrt2 * K + K * K) * norm;

    // 2nd-order Butterworth HP
    Biquad hp;
    hp.b0 = 1.0 * norm;
    hp.b1 = -2.0 * hp.b0;
    hp.b2 = hp.b0;
    hp.a1 = lp.a1;
    hp.a2 = lp.a2;

    lp1 = lp;
    lp2 = lp;
    hp1 = hp;
    hp2 = hp;
}

void StereoAnalyzer::LR4Pair::reset() noexcept
{
    lp1.reset();
    lp2.reset();
    hp1.reset();
    hp2.reset();
}

StereoAnalyzer::StereoAnalyzer()
{
    prepare (48000.0);
}

void StereoAnalyzer::prepare (double newSampleRate) noexcept
{
    sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
    // 300 ms time constant for smooth correlation/width ballistics
    alpha = 1.0 - std::exp (-1.0 / (0.30 * sampleRate));

    for (size_t ch = 0; ch < 2; ++ch)
    {
        xoverLow[ch].setCutoff (kCrossoverHz[0], sampleRate);
        xoverMid[ch].setCutoff (kCrossoverHz[1], sampleRate);
        xoverHigh[ch].setCutoff (kCrossoverHz[2], sampleRate);
    }

    // Target ~24 kHz effective scope push rate so 4096 FIFO holds ~170 ms at any sample rate
    scopeDecimFactor = std::max (1, static_cast<int> (std::round (sampleRate / 24000.0)));
    reset();
}

void StereoAnalyzer::reset() noexcept
{
    sumLL = sumRR = sumLR = sumMM = sumSS = 0.0;
    for (auto& b : bands)
        b = {};
    for (size_t ch = 0; ch < 2; ++ch)
    {
        xoverLow[ch].reset();
        xoverMid[ch].reset();
        xoverHigh[ch].reset();
    }
    scopeDecimCounter = 0;
    scopeFifo.reset();
}

void StereoAnalyzer::process (const float* const* channelData, int numChannels, int numSamples) noexcept
{
    if (channelData == nullptr || numSamples <= 0)
        return;

    const float* leftPtr = channelData[0];
    const float* rightPtr = (numChannels > 1 && channelData[1] != nullptr) ? channelData[1] : leftPtr;

    const double oneMinusAlpha = 1.0 - alpha;
    constexpr double invSqrt2 = 0.7071067811865475244;

    for (int i = 0; i < numSamples; ++i)
    {
        const double l = static_cast<double> (leftPtr[i]);
        const double r = static_cast<double> (rightPtr[i]);
        const double m = (l + r) * invSqrt2;
        const double s = (l - r) * invSqrt2;

        sumLL = oneMinusAlpha * sumLL + alpha * (l * l);
        sumRR = oneMinusAlpha * sumRR + alpha * (r * r);
        sumLR = oneMinusAlpha * sumLR + alpha * (l * r);
        sumMM = oneMinusAlpha * sumMM + alpha * (m * m);
        sumSS = oneMinusAlpha * sumSS + alpha * (s * s);

        // 4-band split per channel
        double lBand[4], rBand[4];
        double lRest1 = 0.0, lRest2 = 0.0;
        double rRest1 = 0.0, rRest2 = 0.0;

        xoverLow[0].split (l, lBand[0], lRest1);
        xoverMid[0].split (lRest1, lBand[1], lRest2);
        xoverHigh[0].split (lRest2, lBand[2], lBand[3]);

        xoverLow[1].split (r, rBand[0], rRest1);
        xoverMid[1].split (rRest1, rBand[1], rRest2);
        xoverHigh[1].split (rRest2, rBand[2], rBand[3]);

        for (size_t b = 0; b < kNumBands; ++b)
        {
            const double bl = lBand[b];
            const double br = rBand[b];
            const double bm = (bl + br) * invSqrt2;
            const double bs = (bl - br) * invSqrt2;

            auto& st = bands[b];
            st.sumLL = oneMinusAlpha * st.sumLL + alpha * (bl * bl);
            st.sumRR = oneMinusAlpha * st.sumRR + alpha * (br * br);
            st.sumLR = oneMinusAlpha * st.sumLR + alpha * (bl * br);
            st.sumMM = oneMinusAlpha * st.sumMM + alpha * (bm * bm);
            st.sumSS = oneMinusAlpha * st.sumSS + alpha * (bs * bs);
        }

        if (++scopeDecimCounter >= scopeDecimFactor)
        {
            scopeDecimCounter = 0;
            scopeFifo.push (StereoPair { static_cast<float> (l), static_cast<float> (r) });
        }
    }
}

StereoSnapshot StereoAnalyzer::getSnapshot() const noexcept
{
    StereoSnapshot out;
    constexpr double eps = 1.0e-12;

    const double totalPower = sumLL + sumRR;
    out.signalActive = (totalPower > 1.0e-10);

    if (out.signalActive)
    {
        const double denom = std::sqrt (std::max (eps, sumLL * sumRR));
        out.correlation = std::clamp (sumLR / denom, -1.0, 1.0);

        const double rmsL = std::sqrt (std::max (0.0, sumLL));
        const double rmsR = std::sqrt (std::max (0.0, sumRR));
        const double rmsSum = rmsL + rmsR;
        out.balance = (rmsSum > eps) ? std::clamp ((rmsR - rmsL) / rmsSum, -1.0, 1.0) : 0.0;
        out.balanceDb = 10.0 * std::log10 (std::max (eps, sumRR) / std::max (eps, sumLL));
        out.balanceDb = std::clamp (out.balanceDb, -48.0, 48.0);

        const double rmsM = std::sqrt (std::max (0.0, sumMM));
        const double rmsS = std::sqrt (std::max (0.0, sumSS));
        out.overallWidth = (rmsM + rmsS > eps) ? std::clamp (rmsS / (rmsM + rmsS), 0.0, 1.0) : 0.0;
    }

    for (size_t b = 0; b < kNumBands; ++b)
    {
        const auto& st = bands[b];
        const double p = 0.5 * (st.sumLL + st.sumRR);
        out.bandLevelDb[b] = (p > 1.0e-14) ? (10.0 * std::log10 (p)) : -144.0;

        if (p > 1.0e-11)
        {
            const double denom = std::sqrt (std::max (eps, st.sumLL * st.sumRR));
            out.bandCorrelation[b] = std::clamp (st.sumLR / denom, -1.0, 1.0);

            const double rmsM = std::sqrt (std::max (0.0, st.sumMM));
            const double rmsS = std::sqrt (std::max (0.0, st.sumSS));
            out.bandWidth[b] = (rmsM + rmsS > eps) ? std::clamp (rmsS / (rmsM + rmsS), 0.0, 1.0) : 0.0;
        }
        else
        {
            out.bandCorrelation[b] = 1.0;
            out.bandWidth[b] = 0.0;
        }
    }

    // Mono-compatibility warning when low end (< 120 Hz) is active (> -50 dBFS) and wide/out-of-phase
    out.lowEndMonoWarning = (out.bandLevelDb[0] > -50.0)
        && (out.bandCorrelation[0] < 0.5 || out.bandWidth[0] > 0.45);

    return out;
}

} // namespace rare::dsp
