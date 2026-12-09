#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

juce::AudioProcessorValueTreeState::ParameterLayout RareMeterAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "ab_reference", 1 }, "Reference A/B (B = Ref)", false));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "level_match", 1 }, "Reference Level Match", true));

    params.push_back (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { "platform_preview", 1 }, "Platform Preview", 0, 16, 0));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "auto_reset", 1 }, "Auto-Reset on Song Start", true));

    return { params.begin(), params.end() };
}

RareMeterAudioProcessor::RareMeterAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RareMeterParams", createParameterLayout())
{
    abParam = apvts.getRawParameterValue ("ab_reference");
    levelMatchParam = apvts.getRawParameterValue ("level_match");
    platformParam = apvts.getRawParameterValue ("platform_preview");
    autoResetParam = apvts.getRawParameterValue ("auto_reset");

    // Allow external platforms.json next to executable/plugin to override embedded table without recompiling
    const auto localJson = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                               .getParentDirectory()
                               .getChildFile ("platforms.json");
    if (localJson.existsAsFile())
        platformModel.loadFromFile (localJson);
}

void RareMeterAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    const int numCh = std::clamp (getTotalNumInputChannels(), 1, 2);

    loudnessEngine.prepare (currentSampleRate, numCh);
    stereoAnalyzer.prepare (currentSampleRate);
    spectrumAnalyzer.prepare (currentSampleRate);
    referencePlayer.prepare (currentSampleRate);
    referencePlayer.resetCrossfade();
    retroSfx.prepare (currentSampleRate);

    previewSmoothedGain = 1.0f;
    previewGainSmoothCoeff = static_cast<float> (1.0 - std::exp (-1.0 / (0.015 * currentSampleRate)));
    previewGainEngaged = false;

    prevHostPlaying = false;
    standaloneClockSec = 0.0;
    timelineBucketAccumSec = 0.0;
    timelineBucketMin = 0.0f;
    timelineBucketMax = 0.0f;
    timelineBucketHasData = false;
    timelineFifo.reset();

    loudnessBox.write (loudnessEngine.getSnapshot (0.0, false));
    stereoBox.write (stereoAnalyzer.getSnapshot());
}

void RareMeterAudioProcessor::releaseResources()
{
}

bool RareMeterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    const auto mainIn = layouts.getMainInputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono()
        && mainOut != juce::AudioChannelSet::stereo())
        return false;

    return mainOut == mainIn;
}

void RareMeterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                            juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midiMessages);

    const int numSamples = buffer.getNumSamples();
    const int totalNumInputChannels = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();

    for (int ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numSamples <= 0 || totalNumInputChannels <= 0)
        return;

    // 1. Read DAW transport playhead (or free-run clock in Standalone when no host playhead exists)
    double dawTimeSec = standaloneClockSec;
    bool isPlaying = false;
    bool hasHostPlayhead = false;

    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition())
        {
            hasHostPlayhead = true;
            isPlaying = pos->getIsPlaying();
            if (const auto t = pos->getTimeInSeconds(); t.hasValue())
            {
                dawTimeSec = std::max (0.0, *t);
            }
            else if (const auto ppq = pos->getPpqPosition(); ppq.hasValue())
            {
                const double bpm = pos->getBpm().orFallback (120.0);
                if (bpm > 1.0)
                    dawTimeSec = std::max (0.0, (*ppq) * (60.0 / bpm));
            }
        }
    }

    if (! hasHostPlayhead)
    {
        isPlaying = true;
        dawTimeSec = standaloneClockSec;
        standaloneClockSec += static_cast<double> (numSamples) / currentSampleRate;
    }

    lastDawTimeSec.store (dawTimeSec, std::memory_order_relaxed);
    lastIsPlaying.store (isPlaying, std::memory_order_relaxed);

    // 2. Manual reset or Auto-reset on DAW transport start from song start
    const bool autoReset = (autoResetParam != nullptr) && (autoResetParam->load (std::memory_order_relaxed) >= 0.5f);
    const bool transportStartedAtZero = hasHostPlayhead && (! prevHostPlaying) && isPlaying && (dawTimeSec < 0.25);
    prevHostPlaying = isPlaying;

    if (pendingReset.exchange (false, std::memory_order_acq_rel) || (autoReset && transportStartedAtZero))
    {
        loudnessEngine.reset();
        stereoAnalyzer.reset();
        resetEpoch.fetch_add (1, std::memory_order_release);
    }

    // 3. Meter the dry, pre-preview, pre-A/B DAW Mix input (zero allocations, zero locks!)
    const int meterChannels = std::min (totalNumInputChannels, 2);
    const float* readPtrs[2] = {
        buffer.getReadPointer (0),
        (meterChannels > 1) ? buffer.getReadPointer (1) : nullptr
    };

    loudnessEngine.process (readPtrs, meterChannels, numSamples);
    stereoAnalyzer.process (readPtrs, meterChannels, numSamples);
    spectrumAnalyzer.pushAudioBlock (readPtrs, meterChannels, numSamples);

    const auto loudSnap = loudnessEngine.getSnapshot (dawTimeSec, isPlaying);
    const auto stereoSnap = stereoAnalyzer.getSnapshot();
    loudnessBox.write (loudSnap);
    stereoBox.write (stereoSnap);

    // Push progressive Mix timeline waveform buckets (~50 ms cadence) when playing
    if (isPlaying)
    {
        const float* l = readPtrs[0];
        const float* r = (readPtrs[1] != nullptr) ? readPtrs[1] : l;
        for (int i = 0; i < numSamples; ++i)
        {
            const float mono = 0.5f * (l[i] + r[i]);
            if (! timelineBucketHasData)
            {
                timelineBucketMin = mono;
                timelineBucketMax = mono;
                timelineBucketHasData = true;
            }
            else
            {
                if (mono < timelineBucketMin) timelineBucketMin = mono;
                if (mono > timelineBucketMax) timelineBucketMax = mono;
            }
        }
        timelineBucketAccumSec += static_cast<double> (numSamples) / currentSampleRate;
        if (timelineBucketAccumSec >= 0.05)
        {
            timelineFifo.push (TimelineAudioEvent {
                dawTimeSec, timelineBucketMin, timelineBucketMax,
                loudSnap.momentaryLufs, loudSnap.shortTermLufs
            });
            timelineBucketAccumSec = 0.0;
            timelineBucketMin = 0.0f;
            timelineBucketMax = 0.0f;
            timelineBucketHasData = false;
        }
    }

    // 4. Reference A/B switching (click-free 15 ms crossfade)
    const bool listenRef = (abParam != nullptr) && (abParam->load (std::memory_order_relaxed) >= 0.5f);
    const bool levelMatchOn = (levelMatchParam != nullptr) && (levelMatchParam->load (std::memory_order_relaxed) >= 0.5f);
    const auto matchMode = static_cast<rare::dsp::LevelMatchMode> (levelMatchMode.load (std::memory_order_relaxed));

    const double matchDb = referencePlayer.computeLevelMatchGainDb (
        loudSnap.integratedLufs, loudSnap.hasIntegrated, loudSnap.shortTermLufs, matchMode, levelMatchOn);
    const double refGainLinear = std::pow (10.0, matchDb / 20.0);

    const bool refModifiedBuffer = referencePlayer.processAudio (
        buffer, dawTimeSec, isPlaying, listenRef, refGainLinear);

    auto applyRetroSfxIfActive = [&] () noexcept
    {
        const bool sfxAllowed = (! isNonRealtime())
            && (getTheme() == rare::ui::ThemeId::EightBit)
            && getRetroSfxEnabled();
        float* writePtrs[2] = {
            buffer.getWritePointer (0),
            (totalNumOutputChannels > 1) ? buffer.getWritePointer (1) : nullptr
        };
        retroSfx.processAdd (writePtrs, std::min (totalNumOutputChannels, 2), numSamples, sfxAllowed);
    };

    if (refModifiedBuffer && listenRef)
    {
        // Do not stack Mix platform preview gain on top of Reference playback
        previewSmoothedGain = 1.0f;
        previewGainEngaged = false;
        applyRetroSfxIfActive();
        return;
    }

    // 5. Streaming Platform Preview (only when active; bit-identical pass-through when Off!)
    const int platIdx = getPlatformIndex();
    const bool previewActive = (platIdx >= 0);

    if (! previewActive && ! previewGainEngaged)
    {
        applyRetroSfxIfActive();
        return; // Bit-identical pass-through when idle!
    }

    double gainDb = 0.0;
    double ceilingDb = 0.0;
    bool limiterActive = false;

    if (previewActive)
    {
        platformModel.evaluateGainOnly (platIdx, loudSnap.integratedLufs, loudSnap.hasIntegrated,
                                        loudSnap.truePeakMaxDbTP, gainDb, ceilingDb, limiterActive);
        previewGainEngaged = true;
    }

    const float targetGain = previewActive ? static_cast<float> (std::pow (10.0, gainDb / 20.0)) : 1.0f;
    const float ceilingLinear = static_cast<float> (std::pow (10.0, ceilingDb / 20.0));

    float* outL = buffer.getWritePointer (0);
    float* outR = (totalNumOutputChannels > 1) ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        previewSmoothedGain += previewGainSmoothCoeff * (targetGain - previewSmoothedGain);

        float sL = outL[i] * previewSmoothedGain;
        float sR = (outR != nullptr) ? (outR[i] * previewSmoothedGain) : 0.0f;

        if (limiterActive && ceilingLinear > 1e-4f)
        {
            const float peak = std::max (std::abs (sL), std::abs (sR));
            if (peak > ceilingLinear)
            {
                const float scale = ceilingLinear / peak;
                sL *= scale;
                sR *= scale;
            }
        }

        outL[i] = sL;
        if (outR != nullptr)
            outR[i] = sR;
    }

    // Once Preview is Off and smoothed gain has converged close to unity, snap cleanly to exact bit-identical bypass
    if (! previewActive && std::abs (previewSmoothedGain - 1.0f) < 5.0e-4f)
    {
        previewSmoothedGain = 1.0f;
        previewGainEngaged = false;
    }

    applyRetroSfxIfActive();
}

juce::AudioProcessorEditor* RareMeterAudioProcessor::createEditor()
{
    return new RareMeterAudioProcessorEditor (*this);
}

void RareMeterAudioProcessor::setListenReference (bool listenRef)
{
    if (auto* p = apvts.getParameter ("ab_reference"))
        p->setValueNotifyingHost (listenRef ? 1.0f : 0.0f);
}

bool RareMeterAudioProcessor::getListenReference() const noexcept
{
    return (abParam != nullptr) && (abParam->load (std::memory_order_relaxed) >= 0.5f);
}

void RareMeterAudioProcessor::setLevelMatchEnabled (bool enabled)
{
    if (auto* p = apvts.getParameter ("level_match"))
        p->setValueNotifyingHost (enabled ? 1.0f : 0.0f);
}

bool RareMeterAudioProcessor::getLevelMatchEnabled() const noexcept
{
    return (levelMatchParam != nullptr) && (levelMatchParam->load (std::memory_order_relaxed) >= 0.5f);
}

void RareMeterAudioProcessor::setLevelMatchMode (rare::dsp::LevelMatchMode mode) noexcept
{
    levelMatchMode.store (static_cast<int> (mode), std::memory_order_relaxed);
}

rare::dsp::LevelMatchMode RareMeterAudioProcessor::getLevelMatchMode() const noexcept
{
    return static_cast<rare::dsp::LevelMatchMode> (levelMatchMode.load (std::memory_order_relaxed));
}

void RareMeterAudioProcessor::setPlatformIndex (int platformIndex)
{
    const int numPlats = static_cast<int> (platformModel.getPlatforms().size());
    const int clamped = (platformIndex < 0 || platformIndex >= numPlats) ? 0 : (platformIndex + 1);
    if (auto* p = apvts.getParameter ("platform_preview"))
        p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (clamped)));
}

int RareMeterAudioProcessor::getPlatformIndex() const noexcept
{
    if (platformParam == nullptr)
        return -1;
    const int raw = static_cast<int> (std::lround (platformParam->load (std::memory_order_relaxed)));
    const int idx = raw - 1;
    if (idx < 0 || static_cast<size_t> (idx) >= platformModel.getPlatforms().size())
        return -1;
    return idx;
}

void RareMeterAudioProcessor::setAutoResetOnSongStart (bool enabled)
{
    if (auto* p = apvts.getParameter ("auto_reset"))
        p->setValueNotifyingHost (enabled ? 1.0f : 0.0f);
}

bool RareMeterAudioProcessor::getAutoResetOnSongStart() const noexcept
{
    return (autoResetParam != nullptr) && (autoResetParam->load (std::memory_order_relaxed) >= 0.5f);
}

void RareMeterAudioProcessor::setTheme (rare::ui::ThemeId theme, bool crtEnabled) noexcept
{
    themeId.store (static_cast<int> (theme), std::memory_order_relaxed);
    crtGlowEnabled.store (crtEnabled, std::memory_order_relaxed);
}

rare::ui::ThemeId RareMeterAudioProcessor::getTheme() const noexcept
{
    return static_cast<rare::ui::ThemeId> (themeId.load (std::memory_order_relaxed));
}

bool RareMeterAudioProcessor::getCrtGlowEnabled() const noexcept
{
    return crtGlowEnabled.load (std::memory_order_relaxed);
}

void RareMeterAudioProcessor::setEightBitPalette (rare::ui::EightBitPalette palette) noexcept
{
    eightBitPalette.store (std::clamp (static_cast<int> (palette), 0, 3), std::memory_order_relaxed);
}

rare::ui::EightBitPalette RareMeterAudioProcessor::getEightBitPalette() const noexcept
{
    return static_cast<rare::ui::EightBitPalette> (std::clamp (eightBitPalette.load (std::memory_order_relaxed), 0, 3));
}

void RareMeterAudioProcessor::setRetroSfxEnabled (bool enabled) noexcept
{
    retroSfxEnabled.store (enabled, std::memory_order_relaxed);
}

bool RareMeterAudioProcessor::getRetroSfxEnabled() const noexcept
{
    return retroSfxEnabled.load (std::memory_order_relaxed);
}

void RareMeterAudioProcessor::triggerRetroSfx (rare::dsp::RetroSfxId sfx) noexcept
{
    if (getTheme() == rare::ui::ThemeId::EightBit && getRetroSfxEnabled())
        retroSfx.trigger (sfx);
}

void RareMeterAudioProcessor::setLayoutPreset (rare::ui::LayoutPreset preset) noexcept
{
    layoutPreset.store (static_cast<int> (preset), std::memory_order_relaxed);
}

rare::ui::LayoutPreset RareMeterAudioProcessor::getLayoutPreset() const noexcept
{
    return static_cast<rare::ui::LayoutPreset> (layoutPreset.load (std::memory_order_relaxed));
}

void RareMeterAudioProcessor::setSpectrumConfig (const rare::dsp::SpectrumConfig& cfg) noexcept
{
    specFftOrder.store (std::clamp (cfg.fftOrder, 11, 14), std::memory_order_relaxed);
    specSmoothing.store (static_cast<int> (cfg.smoothing), std::memory_order_relaxed);
    specTilt.store (cfg.slopeTiltDbPerOct, std::memory_order_relaxed);
    specChannelMode.store (static_cast<int> (cfg.channelMode), std::memory_order_relaxed);
    specAverageMode.store (cfg.averageMode, std::memory_order_relaxed);
}

rare::dsp::SpectrumConfig RareMeterAudioProcessor::getSpectrumConfig() const noexcept
{
    rare::dsp::SpectrumConfig cfg;
    cfg.fftOrder = specFftOrder.load (std::memory_order_relaxed);
    cfg.smoothing = static_cast<rare::dsp::SpectrumSmoothing> (specSmoothing.load (std::memory_order_relaxed));
    cfg.slopeTiltDbPerOct = specTilt.load (std::memory_order_relaxed);
    cfg.channelMode = static_cast<rare::dsp::SpectrumChannelMode> (specChannelMode.load (std::memory_order_relaxed));
    cfg.averageMode = specAverageMode.load (std::memory_order_relaxed);
    return cfg;
}

void RareMeterAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("RareMeterState");
    root.setProperty ("schemaVersion", 1, nullptr);

    // APVTS parameters
    root.addChild (apvts.copyState(), -1, nullptr);

    // UI & Meter preferences
    root.setProperty ("themeId", themeId.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("eightBitPalette", eightBitPalette.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("crtGlow", crtGlowEnabled.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("retroSfx", retroSfxEnabled.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("layoutPreset", layoutPreset.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("levelMatchMode", levelMatchMode.load (std::memory_order_relaxed), nullptr);

    root.setProperty ("specFftOrder", specFftOrder.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("specSmoothing", specSmoothing.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("specTilt", specTilt.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("specChannelMode", specChannelMode.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("specAverageMode", specAverageMode.load (std::memory_order_relaxed), nullptr);

    // Reference slots (paths, offsets, drop markers, active slot)
    juce::ValueTree refs ("ReferenceSlots");
    refs.setProperty ("activeSlot", referencePlayer.getActiveSlot(), nullptr);
    for (int i = 0; i < rare::dsp::ReferencePlayer::kMaxSlots; ++i)
    {
        juce::ValueTree slot ("Slot");
        slot.setProperty ("index", i, nullptr);
        slot.setProperty ("offsetSec", referencePlayer.getOffsetSeconds (i), nullptr);
        slot.setProperty ("mixDropSec", referencePlayer.getMixDropMarker (i), nullptr);
        slot.setProperty ("refDropSec", referencePlayer.getRefDropMarker (i), nullptr);
        if (auto track = referencePlayer.getSlotData (i); track != nullptr)
            slot.setProperty ("filePath", juce::String (track->filePath), nullptr);
        refs.addChild (slot, -1, nullptr);
    }
    root.addChild (refs, -1, nullptr);

    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void RareMeterAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    const auto root = juce::ValueTree::fromXml (*xml);
    if (! root.isValid() || ! root.hasType ("RareMeterState"))
        return;

    if (const auto paramsTree = root.getChildWithName (apvts.state.getType()); paramsTree.isValid())
        apvts.replaceState (paramsTree);

    themeId.store (std::clamp (static_cast<int> (root.getProperty ("themeId", 0)), 0, 1), std::memory_order_relaxed);
    eightBitPalette.store (std::clamp (static_cast<int> (root.getProperty ("eightBitPalette", 0)), 0, 3), std::memory_order_relaxed);
    crtGlowEnabled.store (static_cast<bool> (root.getProperty ("crtGlow", true)), std::memory_order_relaxed);
    retroSfxEnabled.store (static_cast<bool> (root.getProperty ("retroSfx", true)), std::memory_order_relaxed);
    layoutPreset.store (std::clamp (static_cast<int> (root.getProperty ("layoutPreset", 0)), 0, 4), std::memory_order_relaxed);
    levelMatchMode.store (std::clamp (static_cast<int> (root.getProperty ("levelMatchMode", 0)), 0, 1), std::memory_order_relaxed);

    specFftOrder.store (std::clamp (static_cast<int> (root.getProperty ("specFftOrder", 12)), 11, 14), std::memory_order_relaxed);
    specSmoothing.store (std::clamp (static_cast<int> (root.getProperty ("specSmoothing", 2)), 0, 2), std::memory_order_relaxed);
    specTilt.store (static_cast<double> (root.getProperty ("specTilt", 3.0)), std::memory_order_relaxed);
    specChannelMode.store (std::clamp (static_cast<int> (root.getProperty ("specChannelMode", 0)), 0, 4), std::memory_order_relaxed);
    specAverageMode.store (static_cast<bool> (root.getProperty ("specAverageMode", false)), std::memory_order_relaxed);

    if (const auto refs = root.getChildWithName ("ReferenceSlots"); refs.isValid())
    {
        referencePlayer.setActiveSlot (static_cast<int> (refs.getProperty ("activeSlot", 0)));
        for (int c = 0; c < refs.getNumChildren(); ++c)
        {
            const auto slot = refs.getChild (c);
            const int idx = static_cast<int> (slot.getProperty ("index", -1));
            if (idx < 0 || idx >= rare::dsp::ReferencePlayer::kMaxSlots)
                continue;

            referencePlayer.setOffsetSeconds (idx, static_cast<double> (slot.getProperty ("offsetSec", 0.0)));
            referencePlayer.setMixDropMarker (idx, static_cast<double> (slot.getProperty ("mixDropSec", -1.0)));
            referencePlayer.setRefDropMarker (idx, static_cast<double> (slot.getProperty ("refDropSec", -1.0)));

            const juce::String pathStr = slot.getProperty ("filePath", "").toString();
            if (pathStr.isNotEmpty())
            {
                const juce::File f (pathStr);
                if (f.existsAsFile())
                    referencePlayer.loadFileAsync (idx, f);
            }
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RareMeterAudioProcessor();
}
