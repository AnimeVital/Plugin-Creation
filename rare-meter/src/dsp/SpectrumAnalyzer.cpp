#include "SpectrumAnalyzer.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace rare::dsp
{

namespace
{
constexpr float kMinDb = -120.0f;

float extractChannelSample (float l, float r, SpectrumChannelMode mode) noexcept
{
    constexpr float invSqrt2 = 0.7071067811865475244f;
    switch (mode)
    {
        case SpectrumChannelMode::Stereo: return 0.5f * (l + r); // mono-summed fallback; Stereo mode averages L & R power in FFT
        case SpectrumChannelMode::Mid:    return (l + r) * invSqrt2;
        case SpectrumChannelMode::Side:   return (l - r) * invSqrt2;
        case SpectrumChannelMode::Left:   return l;
        case SpectrumChannelMode::Right:  return r;
    }
    return 0.5f * (l + r);
}

void computeMagnitudePowerSpectrum (juce::dsp::FFT& fft,
                                    const std::vector<float>& window,
                                    const float* samples,
                                    int fftSize,
                                    std::vector<float>& fftBuf,
                                    std::vector<float>& outPower)
{
    const size_t n = static_cast<size_t> (fftSize);
    fftBuf.assign (n * 2, 0.0f);

    // Hann window coherent gain is 0.5; normalize so a 0 dBFS sine reads 0 dBFS peak
    const float scale = 2.0f / (static_cast<float> (fftSize) * 0.5f);
    for (size_t i = 0; i < n; ++i)
        fftBuf[i] = samples[i] * window[i];

    fft.performFrequencyOnlyForwardTransform (fftBuf.data());

    const size_t numBins = n / 2 + 1;
    outPower.resize (numBins);
    for (size_t k = 0; k < numBins; ++k)
    {
        const float mag = fftBuf[k] * scale;
        outPower[k] = mag * mag;
    }
}

void resampleAndSmooth (const std::vector<float>& linearPower,
                        int fftSize,
                        double sampleRate,
                        const SpectrumConfig& config,
                        std::array<float, SpectrumAnalyzer::kNumDisplayBins>& outDb)
{
    const double binHz = sampleRate / static_cast<double> (fftSize);
    const int maxBin = static_cast<int> (linearPower.size()) - 1;

    double halfOctaveFactor = 1.0;
    if (config.smoothing == SpectrumSmoothing::SixthOctave)
        halfOctaveFactor = std::pow (2.0, 1.0 / 12.0);
    else if (config.smoothing == SpectrumSmoothing::ThirdOctave)
        halfOctaveFactor = std::pow (2.0, 1.0 / 6.0);

    for (int i = 0; i < SpectrumAnalyzer::kNumDisplayBins; ++i)
    {
        const double f = static_cast<double> (SpectrumAnalyzer::binIndexToFrequency (i));
        double power = 0.0;

        if (config.smoothing == SpectrumSmoothing::None)
        {
            const double fPrev = (i > 0) ? static_cast<double> (SpectrumAnalyzer::binIndexToFrequency (i - 1)) : (f * 0.97);
            const double fNext = (i + 1 < SpectrumAnalyzer::kNumDisplayBins)
                ? static_cast<double> (SpectrumAnalyzer::binIndexToFrequency (i + 1)) : (f * 1.03);
            const double fLo = std::sqrt (fPrev * f);
            const double fHi = std::sqrt (f * fNext);
            const int bLo = std::clamp (static_cast<int> (std::floor (fLo / binHz)), 1, maxBin);
            const int bHi = std::clamp (static_cast<int> (std::ceil (fHi / binHz)), bLo, maxBin);

            if (bHi > bLo)
            {
                double peakP = 0.0;
                for (int b = bLo; b <= bHi; ++b)
                    peakP = std::max (peakP, static_cast<double> (linearPower[static_cast<size_t> (b)]));
                power = peakP;
            }
            else
            {
                const double exactBin = f / binHz;
                const int b0 = std::clamp (static_cast<int> (std::floor (exactBin)), 1, maxBin);
                const int b1 = std::clamp (b0 + 1, 1, maxBin);
                const double frac = exactBin - std::floor (exactBin);
                power = linearPower[static_cast<size_t> (b0)] * (1.0 - frac)
                      + linearPower[static_cast<size_t> (b1)] * frac;
            }
        }
        else
        {
            const double fLow = f / halfOctaveFactor;
            const double fHigh = f * halfOctaveFactor;
            const int bLow = std::clamp (static_cast<int> (std::floor (fLow / binHz)), 1, maxBin);
            const int bHigh = std::clamp (static_cast<int> (std::ceil (fHigh / binHz)), bLow, maxBin);

            double sum = 0.0;
            for (int b = bLow; b <= bHigh; ++b)
                sum += static_cast<double> (linearPower[static_cast<size_t> (b)]);
            power = sum / static_cast<double> (bHigh - bLow + 1);
        }

        float db = (power > 1.0e-12) ? static_cast<float> (10.0 * std::log10 (power)) : kMinDb;

        // Apply slope tilt anchored at 1000 Hz (e.g. +3 dB/oct makes pink noise flat!)
        if (std::abs (config.slopeTiltDbPerOct) > 1.0e-6)
        {
            const double octavesFrom1k = std::log2 (f / 1000.0);
            db += static_cast<float> (config.slopeTiltDbPerOct * octavesFrom1k);
        }

        outDb[static_cast<size_t> (i)] = std::clamp (db, kMinDb, 12.0f);
    }
}
} // namespace

float SpectrumAnalyzer::binIndexToFrequency (int index) noexcept
{
    const double t = static_cast<double> (std::clamp (index, 0, kNumDisplayBins - 1))
                   / static_cast<double> (kNumDisplayBins - 1);
    return static_cast<float> (kMinFreqHz * std::pow (kMaxFreqHz / kMinFreqHz, t));
}

int SpectrumAnalyzer::frequencyToBinIndex (double freqHz) noexcept
{
    const double clamped = std::clamp (freqHz, kMinFreqHz, kMaxFreqHz);
    const double t = std::log (clamped / kMinFreqHz) / std::log (kMaxFreqHz / kMinFreqHz);
    return std::clamp (static_cast<int> (std::round (t * (kNumDisplayBins - 1))), 0, kNumDisplayBins - 1);
}

SpectrumAnalyzer::SpectrumAnalyzer()
    : storage (std::make_unique<Storage>())
{
    for (int i = 0; i < kNumDisplayBins; ++i)
        binFreqsHz[static_cast<size_t> (i)] = binIndexToFrequency (i);

    rebuildFftIfNeeded (12);
    reset();
}

void SpectrumAnalyzer::rebuildFftIfNeeded (int fftOrder)
{
    const int clampedOrder = std::clamp (fftOrder, 11, kMaxFftOrder);
    if (fft != nullptr && currentFftOrder == clampedOrder)
        return;

    currentFftOrder = clampedOrder;
    fft = std::make_unique<juce::dsp::FFT> (currentFftOrder);
    const size_t fftSize = static_cast<size_t> (1 << currentFftOrder);
    fftBuffer.assign (fftSize * 2, 0.0f);
    window.resize (fftSize);

    for (size_t i = 0; i < fftSize; ++i)
        window[i] = 0.5f * (1.0f - std::cos (2.0f * std::numbers::pi_v<float> * static_cast<float> (i) / static_cast<float> (fftSize - 1)));
}

void SpectrumAnalyzer::prepare (double newSampleRate) noexcept
{
    sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
    reset();
}

void SpectrumAnalyzer::reset() noexcept
{
    storage->audioFifo.reset();
    storage->ringLeft.fill (0.0f);
    storage->ringRight.fill (0.0f);
    ringWritePos = 0;
    samplesAvailable = 0;
    currentDb.fill (kMinDb);
    peakHoldDb.fill (kMinDb);
    averageDb.fill (kMinDb);
    averageFrames = 0;
    for (auto& row : storage->spectrogram)
        row.fill (kMinDb);
    spectrogramHead = 0;
    spectrogramValidRows = 0;
}

void SpectrumAnalyzer::resetPeakHold() noexcept
{
    peakHoldDb.fill (kMinDb);
}

void SpectrumAnalyzer::resetAverage() noexcept
{
    averageDb.fill (kMinDb);
    averageFrames = 0;
}

void SpectrumAnalyzer::pushAudioBlock (const float* const* channelData, int numChannels, int numSamples) noexcept
{
    if (channelData == nullptr || numSamples <= 0)
        return;

    const float* left = channelData[0];
    const float* right = (numChannels > 1 && channelData[1] != nullptr) ? channelData[1] : left;

    for (int i = 0; i < numSamples; ++i)
        storage->audioFifo.push (StereoPair { left[i], right[i] });
}

bool SpectrumAnalyzer::processPendingOnUiThread (const SpectrumConfig& config)
{
    rebuildFftIfNeeded (config.fftOrder);

    StereoPair batch[1024];
    size_t totalPulled = 0;
    while (true)
    {
        const size_t n = storage->audioFifo.popBatch (batch, 1024);
        if (n == 0)
            break;

        for (size_t i = 0; i < n; ++i)
        {
            storage->ringLeft[static_cast<size_t> (ringWritePos)] = batch[i].left;
            storage->ringRight[static_cast<size_t> (ringWritePos)] = batch[i].right;
            ringWritePos = (ringWritePos + 1) & (kMaxFftSize - 1);
        }
        totalPulled += n;
    }

    if (totalPulled == 0)
        return false;

    samplesAvailable = std::min (kMaxFftSize, samplesAvailable + static_cast<int> (totalPulled));
    computeFromRing (config);
    return true;
}

void SpectrumAnalyzer::computeFromRing (const SpectrumConfig& config)
{
    const int fftSize = 1 << currentFftOrder;
    std::vector<float> tempA (static_cast<size_t> (fftSize));
    std::vector<float> tempB;
    std::vector<float> powerA;
    std::vector<float> powerB;

    const int startPos = (ringWritePos - fftSize + kMaxFftSize) & (kMaxFftSize - 1);

    if (config.channelMode == SpectrumChannelMode::Stereo)
    {
        // Average L and R power spectra so hard-panned or stereo-widened content never cancels!
        tempB.resize (static_cast<size_t> (fftSize));
        for (int i = 0; i < fftSize; ++i)
        {
            const int idx = (startPos + i) & (kMaxFftSize - 1);
            tempA[static_cast<size_t> (i)] = storage->ringLeft[static_cast<size_t> (idx)];
            tempB[static_cast<size_t> (i)] = storage->ringRight[static_cast<size_t> (idx)];
        }
        computeMagnitudePowerSpectrum (*fft, window, tempA.data(), fftSize, fftBuffer, powerA);
        computeMagnitudePowerSpectrum (*fft, window, tempB.data(), fftSize, fftBuffer, powerB);
        for (size_t k = 0; k < powerA.size(); ++k)
            powerA[k] = 0.5f * (powerA[k] + powerB[k]);
    }
    else
    {
        for (int i = 0; i < fftSize; ++i)
        {
            const int idx = (startPos + i) & (kMaxFftSize - 1);
            tempA[static_cast<size_t> (i)] = extractChannelSample (storage->ringLeft[static_cast<size_t> (idx)],
                                                                   storage->ringRight[static_cast<size_t> (idx)],
                                                                   config.channelMode);
        }
        computeMagnitudePowerSpectrum (*fft, window, tempA.data(), fftSize, fftBuffer, powerA);
    }

    std::array<float, kNumDisplayBins> frameDb {};
    resampleAndSmooth (powerA, fftSize, sampleRate, config, frameDb);

    // Smooth live temporal ballistics (fast attack, smooth release)
    constexpr float attack = 0.65f;
    constexpr float release = 0.22f;

    ++averageFrames;
    const float avgAlpha = (averageFrames == 1) ? 1.0f : std::max (0.015f, 1.0f / static_cast<float> (averageFrames));

    for (size_t i = 0; i < kNumDisplayBins; ++i)
    {
        const float target = frameDb[i];
        const float coeff = (target > currentDb[i]) ? attack : release;
        currentDb[i] += coeff * (target - currentDb[i]);

        if (target > peakHoldDb[i])
            peakHoldDb[i] = target;

        if (averageFrames == 1)
            averageDb[i] = target;
        else
            averageDb[i] += avgAlpha * (target - averageDb[i]);
    }

    // Push into spectrogram waterfall
    spectrogramHead = (spectrogramHead + 1) % kSpectrogramRows;
    storage->spectrogram[static_cast<size_t> (spectrogramHead)] = frameDb;
    if (spectrogramValidRows < kSpectrogramRows)
        ++spectrogramValidRows;
}

const std::array<float, SpectrumAnalyzer::kNumDisplayBins>& SpectrumAnalyzer::getSpectrogramRow (int ageIndex) const noexcept
{
    const int clamped = std::clamp (ageIndex, 0, kSpectrogramRows - 1);
    const int idx = (spectrogramHead - clamped + kSpectrogramRows) % kSpectrogramRows;
    return storage->spectrogram[static_cast<size_t> (idx)];
}

void SpectrumAnalyzer::computeStaticSpectrum (const float* left,
                                              const float* right,
                                              int numSamples,
                                              double sampleRate,
                                              const SpectrumConfig& config,
                                              std::array<float, kNumDisplayBins>& outDb)
{
    outDb.fill (kMinDb);
    if (left == nullptr || numSamples <= 0)
        return;

    const int order = std::clamp (config.fftOrder, 11, kMaxFftOrder);
    const int fftSize = 1 << order;
    juce::dsp::FFT localFft (order);

    std::vector<float> win (static_cast<size_t> (fftSize));
    for (int i = 0; i < fftSize; ++i)
        win[static_cast<size_t> (i)] = 0.5f * (1.0f - std::cos (2.0f * std::numbers::pi_v<float> * static_cast<float> (i) / static_cast<float> (fftSize - 1)));

    std::vector<float> bufL (static_cast<size_t> (fftSize), 0.0f);
    std::vector<float> bufR (static_cast<size_t> (fftSize), 0.0f);
    std::vector<float> fftBuf;
    std::vector<float> powerAcc (static_cast<size_t> (fftSize / 2 + 1), 0.0f);
    std::vector<float> powerL;
    std::vector<float> powerR;

    const float* rPtr = (right != nullptr) ? right : left;
    const int hop = std::max (fftSize / 2, 1);
    int frames = 0;

    for (int start = 0; start < numSamples; start += hop)
    {
        const int avail = std::min (fftSize, numSamples - start);
        if (avail < fftSize / 4 && frames > 0)
            break;

        bufL.assign (static_cast<size_t> (fftSize), 0.0f);
        if (config.channelMode == SpectrumChannelMode::Stereo)
        {
            bufR.assign (static_cast<size_t> (fftSize), 0.0f);
            for (int i = 0; i < avail; ++i)
            {
                bufL[static_cast<size_t> (i)] = left[start + i];
                bufR[static_cast<size_t> (i)] = rPtr[start + i];
            }
            computeMagnitudePowerSpectrum (localFft, win, bufL.data(), fftSize, fftBuf, powerL);
            computeMagnitudePowerSpectrum (localFft, win, bufR.data(), fftSize, fftBuf, powerR);
            for (size_t k = 0; k < powerAcc.size(); ++k)
                powerAcc[k] += 0.5f * (powerL[k] + powerR[k]);
        }
        else
        {
            for (int i = 0; i < avail; ++i)
                bufL[static_cast<size_t> (i)] = extractChannelSample (left[start + i], rPtr[start + i], config.channelMode);
            computeMagnitudePowerSpectrum (localFft, win, bufL.data(), fftSize, fftBuf, powerL);
            for (size_t k = 0; k < powerAcc.size(); ++k)
                powerAcc[k] += powerL[k];
        }
        ++frames;
        if (start + fftSize >= numSamples)
            break;
    }

    if (frames > 0)
    {
        const float invFrames = 1.0f / static_cast<float> (frames);
        for (float& p : powerAcc)
            p *= invFrames;
        resampleAndSmooth (powerAcc, fftSize, sampleRate, config, outDb);
    }
}

} // namespace rare::dsp
