#include "TruePeakMeter.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace rare::dsp
{

namespace
{
double besselI0 (double x) noexcept
{
    double sum = 1.0;
    double term = 1.0;
    for (int k = 1; k < 40; ++k)
    {
        const double r = (0.5 * x) / static_cast<double> (k);
        term *= r * r;
        sum += term;
        if (term <= 1e-16 * sum)
            break;
    }
    return sum;
}
} // namespace

TruePeakMeter::TruePeakMeter()
{
    buildPolyphaseKernel();
    reset();
}

void TruePeakMeter::buildPolyphaseKernel() noexcept
{
    constexpr double beta = 7.5;
    constexpr double cutoff = 0.5;
    constexpr int half = kTapsPerPhase / 2;
    const double invI0Beta = 1.0 / besselI0 (beta);

    for (int p = 0; p < kOversamplingFactor; ++p)
    {
        const double frac = static_cast<double> (p) / static_cast<double> (kOversamplingFactor);
        double sum = 0.0;
        std::array<double, kTapsPerPhase> taps {};

        for (int k = 0; k < kTapsPerPhase; ++k)
        {
            const double t = static_cast<double> (k - (half - 1)) - frac;
            const double r = t / static_cast<double> (half);
            double w = 0.0;
            if (std::abs (r) < 1.0)
                w = besselI0 (beta * std::sqrt (1.0 - r * r)) * invI0Beta;

            const double sinc = (std::abs (t) < 1e-12)
                ? (2.0 * cutoff)
                : (std::sin (2.0 * std::numbers::pi * cutoff * t) / (std::numbers::pi * t));

            taps[static_cast<size_t> (k)] = sinc * w;
            sum += taps[static_cast<size_t> (k)];
        }

        const double norm = (std::abs (sum) > 1.0e-15) ? (1.0 / sum) : 1.0;
        for (int k = 0; k < kTapsPerPhase; ++k)
            phases[static_cast<size_t> (p)][static_cast<size_t> (k)] = static_cast<float> (taps[static_cast<size_t> (k)] * norm);
    }
}

void TruePeakMeter::prepare (double) noexcept
{
    reset();
}

void TruePeakMeter::reset() noexcept
{
    states = {};
    maxTruePeak = { 0.0f, 0.0f };
    maxSamplePeak = { 0.0f, 0.0f };
    currentTruePeak = { 0.0f, 0.0f };
}

float TruePeakMeter::processSample (int channel, float input) noexcept
{
    const auto ch = static_cast<size_t> (channel);
    auto& st = states[ch];

    // Write into doubled circular buffer so newest-to-oldest is contiguous in reverse
    // Actually store newest at ring[pos] and ring[pos + M], reading backwards or shifting index down:
    // Decrement writePos so ring[writePos + k] is always x[n - k] contiguously!
    st.writePos = (st.writePos - 1) & (kTapsPerPhase - 1);
    st.ring[static_cast<size_t> (st.writePos)] = input;
    st.ring[static_cast<size_t> (st.writePos + kTapsPerPhase)] = input;

    const float absIn = std::abs (input);
    if (absIn > maxSamplePeak[ch])
        maxSamplePeak[ch] = absIn;

    const float* x = st.ring.data() + st.writePos;

    // Phase 0 is exact identity at tap (half - 1) = 7
    float peak = std::abs (x[kTapsPerPhase / 2 - 1]);
    if (absIn > peak)
        peak = absIn;

    // Evaluate interpolated phases 1, 2, 3
    for (int p = 1; p < kOversamplingFactor; ++p)
    {
        const float* h = phases[static_cast<size_t> (p)].data();
        float acc = 0.0f;
        for (int k = 0; k < kTapsPerPhase; ++k)
            acc += x[k] * h[k];

        const float absAcc = std::abs (acc);
        if (absAcc > peak)
            peak = absAcc;
    }

    if (peak > maxTruePeak[ch])
        maxTruePeak[ch] = peak;
    if (peak > currentTruePeak[ch])
        currentTruePeak[ch] = peak;

    return peak;
}

void TruePeakMeter::decayCurrentPeak (double blockDurationSec) noexcept
{
    // Ballistic decay ~20 dB/sec for visual peak meter bars
    const float decay = static_cast<float> (std::pow (10.0, (-20.0 * blockDurationSec) / 20.0));
    for (auto& v : currentTruePeak)
        v *= decay;
}

float TruePeakMeter::getMaxTruePeakLinear() const noexcept
{
    return std::max (maxTruePeak[0], maxTruePeak[1]);
}

float TruePeakMeter::getMaxSamplePeakLinear() const noexcept
{
    return std::max (maxSamplePeak[0], maxSamplePeak[1]);
}

double TruePeakMeter::linearToDb (double linear) noexcept
{
    if (linear <= 1.0e-10)
        return -144.0;
    return 20.0 * std::log10 (linear);
}

double TruePeakMeter::getMaxTruePeakDbTP() const noexcept
{
    return linearToDb (static_cast<double> (getMaxTruePeakLinear()));
}

double TruePeakMeter::getMaxSamplePeakDbFS() const noexcept
{
    return linearToDb (static_cast<double> (getMaxSamplePeakLinear()));
}

double TruePeakMeter::getChannelTruePeakDbTP (int channel) const noexcept
{
    return linearToDb (static_cast<double> (maxTruePeak[static_cast<size_t> (channel)]));
}

double TruePeakMeter::getChannelSamplePeakDbFS (int channel) const noexcept
{
    return linearToDb (static_cast<double> (maxSamplePeak[static_cast<size_t> (channel)]));
}

} // namespace rare::dsp
