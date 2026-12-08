#include "LoudnessEngine.h"
#include <algorithm>
#include <cmath>

namespace rare::dsp
{

LoudnessEngine::LoudnessEngine()
    : intHistCounts (kHistNumBins, 0),
      intHistEnergySum (kHistNumBins, 0.0),
      lraHistCounts (kHistNumBins, 0),
      lraHistEnergySum (kHistNumBins, 0.0)
{
    prepare (48000.0, 2);
}

void LoudnessEngine::prepare (double newSampleRate, int numChannels) noexcept
{
    sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
    activeChannels = std::clamp (numChannels, 1, 2);
    samplesPerSubBlock = sampleRate * 0.01; // exact 10 ms sub-blocks

    kWeight.prepare (sampleRate);
    truePeakMeter.prepare (sampleRate);
    reset();
}

void LoudnessEngine::reset() noexcept
{
    kWeight.reset();
    truePeakMeter.reset();

    subBlockSampleCursor = 0.0;
    subBlockSampleCount = 0;
    subBlockEnergyAcc = 0.0;
    subBlockMaxTruePeak = 0.0f;

    subBlockMeanSq.fill (0.0);
    subBlockTruePeak.fill (0.0f);
    subBlockWritePos = 0;
    totalSubBlocksCompleted = 0;
    subBlocksSinceLastHop = 0;

    momentaryEnergySum = 0.0;
    shortTermEnergySum = 0.0;

    std::fill (intHistCounts.begin(), intHistCounts.end(), uint64_t { 0 });
    std::fill (intHistEnergySum.begin(), intHistEnergySum.end(), 0.0);
    intTotalGatedAbsCount = 0;
    intTotalGatedAbsEnergy = 0.0;

    std::fill (lraHistCounts.begin(), lraHistCounts.end(), uint64_t { 0 });
    std::fill (lraHistEnergySum.begin(), lraHistEnergySum.end(), 0.0);
    lraTotalGatedAbsCount = 0;
    lraTotalGatedAbsEnergy = 0.0;

    currentMomentaryLufs = kSilenceLufs;
    currentShortTermLufs = kSilenceLufs;
    currentIntegratedLufs = kSilenceLufs;
    currentLraLu = 0.0;
    maxMomentaryLufs = kSilenceLufs;
    maxShortTermLufs = kSilenceLufs;
    currentShortTermTruePeakDbTP = kSilenceLufs;
    hasIntegrated = false;
    hasLra = false;
}

double LoudnessEngine::energyToLufs (double weightedMeanSquare) noexcept
{
    if (weightedMeanSquare <= 1.0e-15)
        return kSilenceLufs;
    return -0.691 + 10.0 * std::log10 (weightedMeanSquare);
}

size_t LoudnessEngine::lufsToBin (double lufs) noexcept
{
    const double scaled = (lufs - kHistMinLufs) / kHistBinWidth;
    if (scaled <= 0.0)
        return 0;
    const auto idx = static_cast<size_t> (scaled);
    return (idx >= kHistNumBins) ? (kHistNumBins - 1) : idx;
}

double LoudnessEngine::binToLufsCenter (size_t bin) noexcept
{
    return kHistMinLufs + (static_cast<double> (bin) + 0.5) * kHistBinWidth;
}

void LoudnessEngine::process (const float* const* channelData, int numChannels, int numSamples) noexcept
{
    if (channelData == nullptr || numSamples <= 0)
        return;

    const int chCount = std::clamp (numChannels, 1, 2);
    activeChannels = chCount;

    truePeakMeter.decayCurrentPeak (static_cast<double> (numSamples) / sampleRate);

    const float* left = channelData[0];
    const float* right = (chCount > 1) ? channelData[1] : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = (left != nullptr) ? left[i] : 0.0f;
        const float tpL = truePeakMeter.processSample (0, inL);
        const double kwL = kWeight.processSample (0, static_cast<double> (inL));

        double energy = kwL * kwL;
        float sampleTp = tpL;

        if (right != nullptr)
        {
            const float inR = right[i];
            const float tpR = truePeakMeter.processSample (1, inR);
            const double kwR = kWeight.processSample (1, static_cast<double> (inR));
            energy += kwR * kwR; // G_L = G_R = 1.0 per BS.1770-4
            if (tpR > sampleTp)
                sampleTp = tpR;
        }

        subBlockEnergyAcc += energy;
        if (sampleTp > subBlockMaxTruePeak)
            subBlockMaxTruePeak = sampleTp;

        ++subBlockSampleCount;
        subBlockSampleCursor += 1.0;

        if (subBlockSampleCursor >= samplesPerSubBlock)
        {
            subBlockSampleCursor -= samplesPerSubBlock;
            finalizeSubBlock();
        }
    }
}

void LoudnessEngine::finalizeSubBlock() noexcept
{
    const double meanSq = (subBlockSampleCount > 0)
        ? (subBlockEnergyAcc / static_cast<double> (subBlockSampleCount))
        : 0.0;

    // Remove the outgoing entries from sliding sums before overwriting
    const int outgoingShortIdx = subBlockWritePos;
    shortTermEnergySum -= subBlockMeanSq[static_cast<size_t> (outgoingShortIdx)];

    const int outgoingMomIdx = (subBlockWritePos - kSubBlocksPerMomentary + kSubBlocksPerShortTerm) % kSubBlocksPerShortTerm;
    momentaryEnergySum -= subBlockMeanSq[static_cast<size_t> (outgoingMomIdx)];

    // Store new 10 ms sub-block
    subBlockMeanSq[static_cast<size_t> (subBlockWritePos)] = meanSq;
    subBlockTruePeak[static_cast<size_t> (subBlockWritePos)] = subBlockMaxTruePeak;

    momentaryEnergySum += meanSq;
    shortTermEnergySum += meanSq;

    // Guard against tiny floating-point negative drift
    if (momentaryEnergySum < 0.0) momentaryEnergySum = 0.0;
    if (shortTermEnergySum < 0.0) shortTermEnergySum = 0.0;

    subBlockWritePos = (subBlockWritePos + 1) % kSubBlocksPerShortTerm;
    ++totalSubBlocksCompleted;
    ++subBlocksSinceLastHop;

    // Reset sub-block accumulators
    subBlockSampleCount = 0;
    subBlockEnergyAcc = 0.0;
    subBlockMaxTruePeak = 0.0f;

    // Update live Momentary (400 ms = 40 sub-blocks)
    if (totalSubBlocksCompleted >= kSubBlocksPerMomentary)
    {
        const double momMeanSq = momentaryEnergySum / static_cast<double> (kSubBlocksPerMomentary);
        currentMomentaryLufs = energyToLufs (momMeanSq);
        if (currentMomentaryLufs > maxMomentaryLufs)
            maxMomentaryLufs = currentMomentaryLufs;
    }

    // Update live Short-Term (3000 ms = 300 sub-blocks) & 3s True Peak for PSR
    if (totalSubBlocksCompleted >= kSubBlocksPerShortTerm)
    {
        const double stMeanSq = shortTermEnergySum / static_cast<double> (kSubBlocksPerShortTerm);
        currentShortTermLufs = energyToLufs (stMeanSq);
        if (currentShortTermLufs > maxShortTermLufs)
            maxShortTermLufs = currentShortTermLufs;

        float maxTp3s = 0.0f;
        for (float tp : subBlockTruePeak)
        {
            if (tp > maxTp3s)
                maxTp3s = tp;
        }
        currentShortTermTruePeakDbTP = TruePeakMeter::linearToDb (static_cast<double> (maxTp3s));
    }

    // Every 100 ms (10 sub-blocks), emit exact BS.1770-4 / EBU Tech 3342 gating blocks
    if (subBlocksSinceLastHop >= kSubBlocksPerHop)
    {
        subBlocksSinceLastHop = 0;

        if (totalSubBlocksCompleted >= kSubBlocksPerMomentary)
        {
            // Re-sum 40 sub-blocks directly to guarantee zero accumulated rounding drift
            double exactMomSum = 0.0;
            for (int k = 1; k <= kSubBlocksPerMomentary; ++k)
            {
                const int idx = (subBlockWritePos - k + kSubBlocksPerShortTerm) % kSubBlocksPerShortTerm;
                exactMomSum += subBlockMeanSq[static_cast<size_t> (idx)];
            }
            momentaryEnergySum = exactMomSum;
            recordIntegratedBlock (exactMomSum / static_cast<double> (kSubBlocksPerMomentary));
        }

        if (totalSubBlocksCompleted >= kSubBlocksPerShortTerm)
        {
            double exactStSum = 0.0;
            for (double e : subBlockMeanSq)
                exactStSum += e;
            shortTermEnergySum = exactStSum;
            recordLraBlock (exactStSum / static_cast<double> (kSubBlocksPerShortTerm));
        }
    }
}

void LoudnessEngine::recordIntegratedBlock (double blockMeanSquare) noexcept
{
    const double lufs = energyToLufs (blockMeanSquare);
    if (lufs <= kAbsoluteGateLufs)
        return;

    const size_t bin = lufsToBin (lufs);
    intHistCounts[bin] += 1;
    intHistEnergySum[bin] += blockMeanSquare;
    intTotalGatedAbsCount += 1;
    intTotalGatedAbsEnergy += blockMeanSquare;

    recomputeIntegrated();
}

void LoudnessEngine::recomputeIntegrated() noexcept
{
    if (intTotalGatedAbsCount == 0)
    {
        currentIntegratedLufs = kSilenceLufs;
        hasIntegrated = false;
        return;
    }

    const double absMeanSq = intTotalGatedAbsEnergy / static_cast<double> (intTotalGatedAbsCount);
    const double relThresholdLufs = energyToLufs (absMeanSq) + kIntegratedRelativeGateLu;

    const size_t startBin = (relThresholdLufs > kAbsoluteGateLufs) ? lufsToBin (relThresholdLufs) : 0;

    uint64_t relCount = 0;
    double relEnergySum = 0.0;

    for (size_t bin = startBin; bin < kHistNumBins; ++bin)
    {
        const uint64_t c = intHistCounts[bin];
        if (c == 0)
            continue;

        // Check bin center strictly above relative threshold for boundary bin accuracy
        if (bin == startBin && binToLufsCenter (bin) <= relThresholdLufs)
            continue;

        relCount += c;
        relEnergySum += intHistEnergySum[bin];
    }

    if (relCount == 0)
    {
        currentIntegratedLufs = kSilenceLufs;
        hasIntegrated = false;
        return;
    }

    currentIntegratedLufs = energyToLufs (relEnergySum / static_cast<double> (relCount));
    hasIntegrated = true;
}

void LoudnessEngine::recordLraBlock (double blockMeanSquare) noexcept
{
    const double lufs = energyToLufs (blockMeanSquare);
    if (lufs <= kAbsoluteGateLufs)
        return;

    const size_t bin = lufsToBin (lufs);
    lraHistCounts[bin] += 1;
    lraHistEnergySum[bin] += blockMeanSquare;
    lraTotalGatedAbsCount += 1;
    lraTotalGatedAbsEnergy += blockMeanSquare;

    recomputeLra();
}

void LoudnessEngine::recomputeLra() noexcept
{
    if (lraTotalGatedAbsCount < 2)
    {
        currentLraLu = 0.0;
        hasLra = false;
        return;
    }

    const double absMeanSq = lraTotalGatedAbsEnergy / static_cast<double> (lraTotalGatedAbsCount);
    const double relThresholdLufs = energyToLufs (absMeanSq) + kLraRelativeGateLu;
    const size_t startBin = (relThresholdLufs > kAbsoluteGateLufs) ? lufsToBin (relThresholdLufs) : 0;

    uint64_t relCount = 0;
    for (size_t bin = startBin; bin < kHistNumBins; ++bin)
    {
        if (bin == startBin && binToLufsCenter (bin) <= relThresholdLufs)
            continue;
        relCount += lraHistCounts[bin];
    }

    if (relCount < 2)
    {
        currentLraLu = 0.0;
        hasLra = false;
        return;
    }

    // EBU Tech 3342: 10th percentile and 95th percentile
    const double targetLow  = 0.10 * static_cast<double> (relCount);
    const double targetHigh = 0.95 * static_cast<double> (relCount);

    uint64_t cumulative = 0;
    double l10 = kHistMinLufs;
    double l95 = kHistMinLufs;
    bool found10 = false;
    bool found95 = false;

    for (size_t bin = startBin; bin < kHistNumBins; ++bin)
    {
        if (bin == startBin && binToLufsCenter (bin) <= relThresholdLufs)
            continue;

        const uint64_t c = lraHistCounts[bin];
        if (c == 0)
            continue;

        const uint64_t nextCum = cumulative + c;
        const double binLufs = binToLufsCenter (bin);

        if (! found10 && static_cast<double> (nextCum) >= targetLow)
        {
            l10 = binLufs;
            found10 = true;
        }
        if (! found95 && static_cast<double> (nextCum) >= targetHigh)
        {
            l95 = binLufs;
            found95 = true;
            break;
        }
        cumulative = nextCum;
    }

    currentLraLu = std::max (0.0, l95 - l10);
    hasLra = true;
}

double LoudnessEngine::getPlrDb() const noexcept
{
    if (! hasIntegrated)
        return 0.0;
    const double tp = truePeakMeter.getMaxTruePeakDbTP();
    if (tp <= kSilenceLufs + 1.0)
        return 0.0;
    return tp - currentIntegratedLufs;
}

double LoudnessEngine::getPsrDb() const noexcept
{
    if (currentShortTermLufs <= kSilenceLufs + 1.0 || currentShortTermTruePeakDbTP <= kSilenceLufs + 1.0)
        return 0.0;
    return currentShortTermTruePeakDbTP - currentShortTermLufs;
}

LoudnessSnapshot LoudnessEngine::getSnapshot (double timelineSec, bool isPlaying) const noexcept
{
    LoudnessSnapshot s;
    s.momentaryLufs = currentMomentaryLufs;
    s.shortTermLufs = currentShortTermLufs;
    s.integratedLufs = currentIntegratedLufs;
    s.loudnessRangeLu = currentLraLu;
    s.maxMomentaryLufs = maxMomentaryLufs;
    s.maxShortTermLufs = maxShortTermLufs;
    s.truePeakMaxDbTP = truePeakMeter.getMaxTruePeakDbTP();
    s.samplePeakMaxDbFS = truePeakMeter.getMaxSamplePeakDbFS();
    s.truePeakLeftDbTP = truePeakMeter.getChannelTruePeakDbTP (0);
    s.truePeakRightDbTP = truePeakMeter.getChannelTruePeakDbTP (activeChannels > 1 ? 1 : 0);
    s.currentTruePeakLeftDbTP = TruePeakMeter::linearToDb (truePeakMeter.getCurrentTruePeakLinear (0));
    s.currentTruePeakRightDbTP = TruePeakMeter::linearToDb (truePeakMeter.getCurrentTruePeakLinear (activeChannels > 1 ? 1 : 0));
    s.plrDb = getPlrDb();
    s.psrDb = getPsrDb();
    s.timelineSec = timelineSec;
    s.isPlaying = isPlaying;
    s.hasIntegrated = hasIntegrated;
    s.hasLra = hasLra;
    return s;
}

} // namespace rare::dsp
