#include "ReferencePlayer.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace rare::dsp
{

const TimedRefFrame* ReferenceTrackData::getFrameAtTime (double refTimeSec) const noexcept
{
    if (frames.empty())
        return nullptr;

    const double clamped = std::clamp (refTimeSec, 0.0, durationSec);
    const auto idx = static_cast<size_t> (std::clamp (
        static_cast<int> (std::floor (clamped / kFrameIntervalSec)),
        0,
        static_cast<int> (frames.size()) - 1));
    return &frames[idx];
}

ReferencePlayer::ReferencePlayer()
{
    prepare (48000.0);
}

ReferencePlayer::~ReferencePlayer()
{
    loaderPool.removeAllJobs (true, 4000);
    for (int i = 0; i < kMaxSlots; ++i)
        slots[static_cast<size_t> (i)].audioPtr.store (nullptr, std::memory_order_release);
}

void ReferencePlayer::prepare (double newHostSampleRate) noexcept
{
    hostSampleRate = (newHostSampleRate > 1000.0) ? newHostSampleRate : 48000.0;
    // 15 ms click-free crossfade
    crossfadeStep = static_cast<float> (1.0 / std::max (1.0, 0.015 * hostSampleRate));
    // 25 ms smooth gain ramp for level matching
    gainSmoothCoeff = static_cast<float> (1.0 - std::exp (-1.0 / (0.025 * hostSampleRate)));
}

void ReferencePlayer::resetCrossfade() noexcept
{
    crossfadePos = 0.0f;
    smoothedRefGain = 1.0f;
}

void ReferencePlayer::setActiveSlot (int slotIndex) noexcept
{
    activeSlot.store (std::clamp (slotIndex, 0, kMaxSlots - 1), std::memory_order_relaxed);
}

void ReferencePlayer::setOffsetSeconds (int slotIndex, double offsetSec) noexcept
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return;
    slots[static_cast<size_t> (slotIndex)].offsetSec.store (std::clamp (offsetSec, -600.0, 600.0), std::memory_order_relaxed);
}

double ReferencePlayer::getOffsetSeconds (int slotIndex) const noexcept
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return 0.0;
    return slots[static_cast<size_t> (slotIndex)].offsetSec.load (std::memory_order_relaxed);
}

void ReferencePlayer::setMixDropMarker (int slotIndex, double mixSec) noexcept
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return;
    slots[static_cast<size_t> (slotIndex)].mixDropSec.store (mixSec, std::memory_order_relaxed);
}

void ReferencePlayer::setRefDropMarker (int slotIndex, double refSec) noexcept
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return;
    slots[static_cast<size_t> (slotIndex)].refDropSec.store (refSec, std::memory_order_relaxed);
}

double ReferencePlayer::getMixDropMarker (int slotIndex) const noexcept
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return -1.0;
    return slots[static_cast<size_t> (slotIndex)].mixDropSec.load (std::memory_order_relaxed);
}

double ReferencePlayer::getRefDropMarker (int slotIndex) const noexcept
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return -1.0;
    return slots[static_cast<size_t> (slotIndex)].refDropSec.load (std::memory_order_relaxed);
}

void ReferencePlayer::alignDrops (int slotIndex) noexcept
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return;
    const auto& s = slots[static_cast<size_t> (slotIndex)];
    const double mixM = s.mixDropSec.load (std::memory_order_relaxed);
    const double refM = s.refDropSec.load (std::memory_order_relaxed);
    if (mixM >= 0.0 && refM >= 0.0)
        setOffsetSeconds (slotIndex, refM - mixM);
}

bool ReferencePlayer::isSlotLoading (int slotIndex) const noexcept
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return false;
    return slots[static_cast<size_t> (slotIndex)].loading.load (std::memory_order_acquire);
}

bool ReferencePlayer::isSlotLoaded (int slotIndex) const noexcept
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return false;
    return slots[static_cast<size_t> (slotIndex)].audioPtr.load (std::memory_order_acquire) != nullptr;
}

std::string ReferencePlayer::getSlotError (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return {};
    std::lock_guard<std::mutex> lock (slots[static_cast<size_t> (slotIndex)].metaMutex);
    return slots[static_cast<size_t> (slotIndex)].lastError;
}

std::shared_ptr<const ReferenceTrackData> ReferencePlayer::getSlotData (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return {};
    std::lock_guard<std::mutex> lock (slots[static_cast<size_t> (slotIndex)].metaMutex);
    return slots[static_cast<size_t> (slotIndex)].ownedData;
}

void ReferencePlayer::publishSlotData (int slotIndex, std::shared_ptr<const ReferenceTrackData> newData)
{
    auto& slot = slots[static_cast<size_t> (slotIndex)];
    std::shared_ptr<const ReferenceTrackData> oldData;

    {
        std::lock_guard<std::mutex> lock (slot.metaMutex);
        oldData = std::move (slot.ownedData);
        slot.ownedData = newData;
        slot.audioPtr.store (newData.get(), std::memory_order_release);
    }

    if (oldData != nullptr)
    {
        std::lock_guard<std::mutex> lock (retireMutex);
        retiredTracks.push_back (RetiredTrack { std::move (oldData), juce::Time::getMillisecondCounter() });
    }
}

void ReferencePlayer::collectGarbageOnMessageThread()
{
    const auto nowMs = juce::Time::getMillisecondCounter();
    std::lock_guard<std::mutex> lock (retireMutex);
    std::erase_if (retiredTracks, [nowMs] (const RetiredTrack& item)
    {
        return (nowMs - item.retireTimestampMs) > 500;
    });
}

void ReferencePlayer::clearSlot (int slotIndex)
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return;

    auto& slot = slots[static_cast<size_t> (slotIndex)];
    slot.loadGeneration.fetch_add (1, std::memory_order_acq_rel);
    slot.loading.store (false, std::memory_order_release);
    publishSlotData (slotIndex, nullptr);

    std::lock_guard<std::mutex> lock (slot.metaMutex);
    slot.lastError.clear();
}

std::shared_ptr<ReferenceTrackData> ReferencePlayer::analyzeBuffer (juce::AudioBuffer<float> stereoAudio,
                                                                    double sourceSampleRate,
                                                                    const std::string& displayName,
                                                                    const std::string& filePath)
{
    auto data = std::make_shared<ReferenceTrackData>();
    data->filePath = filePath;
    data->displayName = displayName;
    data->sampleRate = (sourceSampleRate > 1000.0) ? sourceSampleRate : 48000.0;

    // Ensure exactly 2 channels
    if (stereoAudio.getNumChannels() == 1)
    {
        juce::AudioBuffer<float> dup (2, stereoAudio.getNumSamples());
        dup.copyFrom (0, 0, stereoAudio, 0, 0, stereoAudio.getNumSamples());
        dup.copyFrom (1, 0, stereoAudio, 0, 0, stereoAudio.getNumSamples());
        data->audio = std::move (dup);
    }
    else if (stereoAudio.getNumChannels() >= 2)
    {
        juce::AudioBuffer<float> twoCh (2, stereoAudio.getNumSamples());
        twoCh.copyFrom (0, 0, stereoAudio, 0, 0, stereoAudio.getNumSamples());
        twoCh.copyFrom (1, 0, stereoAudio, 1, 0, stereoAudio.getNumSamples());
        data->audio = std::move (twoCh);
    }
    else
    {
        data->audio.setSize (2, 0);
    }

    const int totalSamples = data->audio.getNumSamples();
    data->durationSec = static_cast<double> (totalSamples) / data->sampleRate;

    if (totalSamples <= 0)
        return data;

    const float* left = data->audio.getReadPointer (0);
    const float* right = data->audio.getReadPointer (1);

    // 1. Build waveform overview buckets
    const size_t numBuckets = std::max<size_t> (1, static_cast<size_t> (std::ceil (data->durationSec * ReferenceTrackData::kWaveformBucketsPerSec)));
    data->waveform.resize (numBuckets);
    const double samplesPerBucket = static_cast<double> (totalSamples) / static_cast<double> (numBuckets);

    for (size_t b = 0; b < numBuckets; ++b)
    {
        const int s0 = std::clamp (static_cast<int> (std::floor (static_cast<double> (b) * samplesPerBucket)), 0, totalSamples - 1);
        const int s1 = std::clamp (static_cast<int> (std::ceil (static_cast<double> (b + 1) * samplesPerBucket)), s0 + 1, totalSamples);
        float minV = 0.0f;
        float maxV = 0.0f;
        for (int i = s0; i < s1; ++i)
        {
            const float mono = 0.5f * (left[i] + right[i]);
            if (mono < minV) minV = mono;
            if (mono > maxV) maxV = mono;
        }
        data->waveform[b] = WaveformPeak { minV, maxV };
    }

    // 2. Run LoudnessEngine + StereoAnalyzer + Time-indexed Spectrum frames
    LoudnessEngine loud;
    loud.prepare (data->sampleRate, 2);

    StereoAnalyzer stereo;
    stereo.prepare (data->sampleRate);

    const int frameStepSamples = std::max (1, static_cast<int> (std::llround (ReferenceTrackData::kFrameIntervalSec * data->sampleRate)));
    SpectrumConfig specCfg;
    specCfg.fftOrder = 12; // 4096-point
    specCfg.smoothing = SpectrumSmoothing::SixthOctave;
    specCfg.slopeTiltDbPerOct = 0.0; // un-tilted; UI applies current tilt live
    specCfg.channelMode = SpectrumChannelMode::Stereo;

    std::array<double, SpectrumAnalyzer::kNumDisplayBins> avgPowerLinear {};
    std::array<double, 4> avgBandWidthAcc {};
    int activeFrameCount = 0;

    for (int pos = 0; pos < totalSamples; pos += frameStepSamples)
    {
        const int chunk = std::min (frameStepSamples, totalSamples - pos);
        const float* ptrs[2] = { left + pos, right + pos };
        loud.process (ptrs, 2, chunk);
        stereo.process (ptrs, 2, chunk);

        const auto loudSnap = loud.getSnapshot (static_cast<double> (pos) / data->sampleRate, true);
        const auto stereoSnap = stereo.getSnapshot();

        TimedRefFrame frame;
        frame.timeSec = static_cast<double> (pos) / data->sampleRate;
        frame.momentaryLufs = loudSnap.momentaryLufs;
        frame.shortTermLufs = loudSnap.shortTermLufs;
        frame.correlation = stereoSnap.correlation;
        frame.bandWidth = stereoSnap.bandWidth;

        // Compute spectrum centered around this frame (up to 4096 samples)
        const int winLen = std::min (4096, totalSamples - pos);
        SpectrumAnalyzer::computeStaticSpectrum (left + pos, right + pos, winLen, data->sampleRate, specCfg, frame.spectrumDb);

        if (loudSnap.momentaryLufs > -60.0)
        {
            for (size_t i = 0; i < SpectrumAnalyzer::kNumDisplayBins; ++i)
                avgPowerLinear[i] += std::pow (10.0, static_cast<double> (frame.spectrumDb[i]) / 10.0);
            for (size_t b = 0; b < 4; ++b)
                avgBandWidthAcc[b] += frame.bandWidth[b];
            ++activeFrameCount;
        }

        data->frames.push_back (frame);
    }

    const auto finalSnap = loud.getSnapshot (data->durationSec, false);
    data->integratedLufs = finalSnap.integratedLufs;
    data->loudnessRangeLu = finalSnap.loudnessRangeLu;
    data->truePeakDbTP = finalSnap.truePeakMaxDbTP;
    data->samplePeakDbFS = finalSnap.samplePeakMaxDbFS;
    data->hasIntegrated = finalSnap.hasIntegrated;

    if (activeFrameCount > 0)
    {
        for (size_t i = 0; i < SpectrumAnalyzer::kNumDisplayBins; ++i)
        {
            const double p = avgPowerLinear[i] / static_cast<double> (activeFrameCount);
            data->averageSpectrumDb[i] = (p > 1e-12) ? static_cast<float> (10.0 * std::log10 (p)) : -120.0f;
        }
        for (size_t b = 0; b < 4; ++b)
            data->averageBandWidth[b] = avgBandWidthAcc[b] / static_cast<double> (activeFrameCount);
    }
    else
    {
        data->averageSpectrumDb.fill (-120.0f);
    }

    return data;
}

bool ReferencePlayer::loadFromBufferSync (int slotIndex,
                                          const juce::AudioBuffer<float>& stereoBuffer,
                                          double bufferSampleRate,
                                          const std::string& displayName,
                                          const std::string& filePath)
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return false;

    auto analyzed = analyzeBuffer (stereoBuffer, bufferSampleRate, displayName, filePath);
    publishSlotData (slotIndex, std::move (analyzed));
    return true;
}

void ReferencePlayer::loadFileAsync (int slotIndex, const juce::File& file)
{
    if (slotIndex < 0 || slotIndex >= kMaxSlots)
        return;

    auto& slot = slots[static_cast<size_t> (slotIndex)];
    const uint64_t gen = slot.loadGeneration.fetch_add (1, std::memory_order_acq_rel) + 1;
    slot.loading.store (true, std::memory_order_release);

    {
        std::lock_guard<std::mutex> lock (slot.metaMutex);
        slot.lastError.clear();
    }

    loaderPool.addJob ([this, slotIndex, file, gen] ()
    {
        auto& s = slots[static_cast<size_t> (slotIndex)];

        juce::AudioFormatManager fm;
        fm.registerBasicFormats();

        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        if (reader == nullptr)
        {
            if (s.loadGeneration.load (std::memory_order_acquire) == gen)
            {
                std::lock_guard<std::mutex> lock (s.metaMutex);
                s.lastError = "Unsupported or unreadable audio file: " + file.getFileName().toStdString();
                s.loading.store (false, std::memory_order_release);
            }
            return;
        }

        // Cap at 30 minutes to prevent pathological OOM on corrupt headers
        const int64_t maxSamples = static_cast<int64_t> (reader->sampleRate * 1800.0);
        const int numSamples = static_cast<int> (std::min<int64_t> (reader->lengthInSamples, maxSamples));
        const int numCh = std::clamp (static_cast<int> (reader->numChannels), 1, 2);

        juce::AudioBuffer<float> buffer (numCh, numSamples);
        reader->read (&buffer, 0, numSamples, 0, true, numCh > 1);

        auto analyzed = analyzeBuffer (std::move (buffer),
                                       reader->sampleRate,
                                       file.getFileNameWithoutExtension().toStdString(),
                                       file.getFullPathName().toStdString());

        if (s.loadGeneration.load (std::memory_order_acquire) == gen)
        {
            publishSlotData (slotIndex, std::move (analyzed));
            s.loading.store (false, std::memory_order_release);
        }
    });
}

double ReferencePlayer::computeLevelMatchGainDb (double mixIntegratedLufs,
                                                 bool mixHasIntegrated,
                                                 double mixShortTermLufs,
                                                 LevelMatchMode mode,
                                                 bool levelMatchEnabled) const noexcept
{
    if (! levelMatchEnabled)
        return 0.0;

    const int idx = activeSlot.load (std::memory_order_relaxed);
    const auto* track = slots[static_cast<size_t> (idx)].audioPtr.load (std::memory_order_acquire);
    if (track == nullptr || ! track->hasIntegrated)
        return 0.0;

    double targetLufs = -144.0;
    if (mode == LevelMatchMode::ShortTermLive && mixShortTermLufs > -60.0)
        targetLufs = mixShortTermLufs;
    else if (mixHasIntegrated && mixIntegratedLufs > -60.0)
        targetLufs = mixIntegratedLufs;
    else
        return 0.0;

    return std::clamp (targetLufs - track->integratedLufs, -24.0, 24.0);
}

bool ReferencePlayer::processAudio (juce::AudioBuffer<float>& buffer,
                                    double dawTimeSec,
                                    bool hostIsPlaying,
                                    bool listenReference,
                                    double targetGainLinear) noexcept
{
    const float targetCrossfade = listenReference ? 1.0f : 0.0f;

    // Bit-identical pass-through fast path when Mix (A) is active and crossfade finished
    if (! listenReference && crossfadePos <= 0.0f)
        return false;

    const int slotIdx = activeSlot.load (std::memory_order_relaxed);
    const auto& slot = slots[static_cast<size_t> (slotIdx)];
    const auto* track = slot.audioPtr.load (std::memory_order_acquire);
    const double offsetSec = slot.offsetSec.load (std::memory_order_relaxed);

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return false;

    const double refRate = (track != nullptr) ? track->sampleRate : hostSampleRate;
    const int refTotalSamples = (track != nullptr) ? track->audio.getNumSamples() : 0;
    const float* refL = (track != nullptr && refTotalSamples > 0) ? track->audio.getReadPointer (0) : nullptr;
    const float* refR = (track != nullptr && refTotalSamples > 0) ? track->audio.getReadPointer (1) : nullptr;
    const double rateRatio = refRate / hostSampleRate;

    double refSampleCursor = (dawTimeSec + offsetSec) * refRate;
    const float clampedGain = static_cast<float> (std::clamp (targetGainLinear, 0.0, 16.0));

    float* outL = buffer.getWritePointer (0);
    float* outR = (numChannels > 1) ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        // Advance smooth crossfade
        if (crossfadePos < targetCrossfade)
            crossfadePos = std::min (targetCrossfade, crossfadePos + crossfadeStep);
        else if (crossfadePos > targetCrossfade)
            crossfadePos = std::max (targetCrossfade, crossfadePos - crossfadeStep);

        // Smooth level-match gain
        smoothedRefGain += gainSmoothCoeff * (clampedGain - smoothedRefGain);

        // Read playhead-synced reference sample (silent when DAW transport stopped or out of bounds)
        float rSampleL = 0.0f;
        float rSampleR = 0.0f;

        if (hostIsPlaying && refL != nullptr && refSampleCursor >= 0.0 && refSampleCursor < static_cast<double> (refTotalSamples - 1))
        {
            const int idx0 = static_cast<int> (refSampleCursor);
            const float frac = static_cast<float> (refSampleCursor - static_cast<double> (idx0));
            rSampleL = (refL[idx0] + frac * (refL[idx0 + 1] - refL[idx0])) * smoothedRefGain;
            rSampleR = (refR[idx0] + frac * (refR[idx0 + 1] - refR[idx0])) * smoothedRefGain;
        }
        refSampleCursor += rateRatio;

        // Equal-power / raised-cosine smooth crossfade
        const float mixWeight = 0.5f * (1.0f + std::cos (std::numbers::pi_v<float> * crossfadePos));
        const float refWeight = 1.0f - mixWeight;

        if (outR != nullptr)
        {
            outL[i] = outL[i] * mixWeight + rSampleL * refWeight;
            outR[i] = outR[i] * mixWeight + rSampleR * refWeight;
        }
        else
        {
            const float rMono = 0.5f * (rSampleL + rSampleR);
            outL[i] = outL[i] * mixWeight + rMono * refWeight;
        }
    }

    return true;
}

} // namespace rare::dsp
