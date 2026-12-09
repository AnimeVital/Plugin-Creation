#include "PluginEditor.h"
#include "ui/themes/EightBitTheme.h"
#include "ui/themes/ModernTheme.h"

RareMeterAudioProcessorEditor::RareMeterAudioProcessorEditor (RareMeterAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);

    addAndMakeVisible (topBar);
    addAndMakeVisible (timeline);
    addAndMakeVisible (loudnessPanel);
    addAndMakeVisible (stereoPanel);
    addAndMakeVisible (spectrumPanel);
    addAndMakeVisible (referencePanel);

    // Wire TopBar callbacks
    topBar.onLayoutPresetChanged = [this] (rare::ui::LayoutPreset preset)
    {
        processorRef.setLayoutPreset (preset);
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Click);
        applyLayoutPreset (preset);
    };
    topBar.onThemeChanged = [this] (rare::ui::ThemeId theme, bool crt, rare::ui::EightBitPalette palette, bool sfx)
    {
        const bool entering8Bit = (processorRef.getTheme() != rare::ui::ThemeId::EightBit) && (theme == rare::ui::ThemeId::EightBit);
        processorRef.setTheme (theme, crt);
        processorRef.setEightBitPalette (palette);
        processorRef.setRetroSfxEnabled (sfx);
        applyTheme (theme, crt, palette, sfx);
        if (entering8Bit)
            processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Theme8Bit);
        else
            processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Click);
    };
    topBar.onPlatformSelected = [this] (int platformIndex)
    {
        processorRef.setPlatformIndex (platformIndex);
        processorRef.triggerRetroSfx (platformIndex >= 0 ? rare::dsp::RetroSfxId::SwitchOn : rare::dsp::RetroSfxId::SwitchOff);
    };

    // Wire Timeline offset drag
    timeline.onOffsetChanged = [this] (double newOffsetSec)
    {
        auto& ref = processorRef.getReferencePlayer();
        ref.setOffsetSeconds (ref.getActiveSlot(), newOffsetSec);
    };

    // Wire Loudness panel callbacks
    loudnessPanel.onResetClicked = [this]
    {
        processorRef.requestMeterReset();
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Reset);
        timeline.clearMixHistory();
        stereoPanel.clearHistory();
        processorRef.getSpectrumAnalyzer().resetPeakHold();
        processorRef.getSpectrumAnalyzer().resetAverage();
    };
    loudnessPanel.onAutoResetToggled = [this] (bool enabled)
    {
        processorRef.setAutoResetOnSongStart (enabled);
        processorRef.triggerRetroSfx (enabled ? rare::dsp::RetroSfxId::SwitchOn : rare::dsp::RetroSfxId::SwitchOff);
    };

    // Wire Spectrum panel callbacks
    spectrumPanel.setConfig (processorRef.getSpectrumConfig());
    spectrumPanel.onConfigChanged = [this] (const rare::dsp::SpectrumConfig& cfg)
    {
        processorRef.setSpectrumConfig (cfg);
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Click);
    };
    spectrumPanel.onResetPeakAvg = [this]
    {
        processorRef.getSpectrumAnalyzer().resetPeakHold();
        processorRef.getSpectrumAnalyzer().resetAverage();
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Reset);
    };

    // Wire Reference panel callbacks
    referencePanel.onSlotSelected = [this] (int slotIdx)
    {
        processorRef.getReferencePlayer().setActiveSlot (slotIdx);
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Click);
    };
    referencePanel.onFileDroppedOrChosen = [this] (const juce::File& file)
    {
        auto& ref = processorRef.getReferencePlayer();
        ref.loadFileAsync (ref.getActiveSlot(), file);
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::RefLoaded);
    };
    referencePanel.onClearSlot = [this]
    {
        auto& ref = processorRef.getReferencePlayer();
        ref.clearSlot (ref.getActiveSlot());
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Reset);
    };
    referencePanel.onAbToggled = [this] (bool listenRef)
    {
        processorRef.setListenReference (listenRef);
        processorRef.triggerRetroSfx (listenRef ? rare::dsp::RetroSfxId::SwitchOn : rare::dsp::RetroSfxId::SwitchOff);
    };
    referencePanel.onLevelMatchToggled = [this] (bool enabled)
    {
        processorRef.setLevelMatchEnabled (enabled);
        processorRef.triggerRetroSfx (enabled ? rare::dsp::RetroSfxId::SwitchOn : rare::dsp::RetroSfxId::SwitchOff);
    };
    referencePanel.onLevelMatchModeChanged = [this] (rare::dsp::LevelMatchMode mode)
    {
        processorRef.setLevelMatchMode (mode);
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Click);
    };
    referencePanel.onOffsetChanged = [this] (double newOffsetSec)
    {
        auto& ref = processorRef.getReferencePlayer();
        ref.setOffsetSeconds (ref.getActiveSlot(), newOffsetSec);
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Click);
    };
    referencePanel.onMarkMixDrop = [this]
    {
        auto& ref = processorRef.getReferencePlayer();
        ref.setMixDropMarker (ref.getActiveSlot(), processorRef.getLastDawTimeSec());
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Snapshot);
    };
    referencePanel.onMarkRefDrop = [this]
    {
        auto& ref = processorRef.getReferencePlayer();
        const int slot = ref.getActiveSlot();
        const double refTime = std::max (0.0, processorRef.getLastDawTimeSec() + ref.getOffsetSeconds (slot));
        ref.setRefDropMarker (slot, refTime);
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::Snapshot);
    };
    referencePanel.onAlignDrops = [this]
    {
        auto& ref = processorRef.getReferencePlayer();
        ref.alignDrops (ref.getActiveSlot());
        processorRef.triggerRetroSfx (rare::dsp::RetroSfxId::RefLoaded);
    };

    lastObservedResetEpoch = processorRef.getResetEpoch();
    loudnessPanel.setAutoResetEnabled (processorRef.getAutoResetOnSongStart());
    applyTheme (processorRef.getTheme(),
                processorRef.getCrtGlowEnabled(),
                processorRef.getEightBitPalette(),
                processorRef.getRetroSfxEnabled());
    applyLayoutPreset (processorRef.getLayoutPreset());

    setResizable (true, true);
    setResizeLimits (900, 560, 2560, 1600);
    setSize (1180, 740);

    startTimerHz (30); // Smooth 30 fps UI with zero audio-thread interference
}

RareMeterAudioProcessorEditor::~RareMeterAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void RareMeterAudioProcessorEditor::applyTheme (rare::ui::ThemeId theme,
                                                bool crtEnabled,
                                                rare::ui::EightBitPalette palette,
                                                bool sfxEnabled)
{
    activeTokens = (theme == rare::ui::ThemeId::EightBit)
        ? rare::ui::makeEightBitTheme (crtEnabled, palette)
        : rare::ui::makeModernTheme();

    lookAndFeel.setTokens (activeTokens);
    topBar.setTokens (activeTokens);
    topBar.setThemeState (theme, crtEnabled, palette, sfxEnabled);
    timeline.setTokens (activeTokens);
    loudnessPanel.setTokens (activeTokens);
    stereoPanel.setTokens (activeTokens);
    spectrumPanel.setTokens (activeTokens);
    referencePanel.setTokens (activeTokens);
    sendLookAndFeelChange();
    repaint();
}

void RareMeterAudioProcessorEditor::applyLayoutPreset (rare::ui::LayoutPreset preset)
{
    currentLayout = preset;
    topBar.setLayoutPreset (preset);

    loudnessPanel.setVisible (preset == rare::ui::LayoutPreset::Full || preset == rare::ui::LayoutPreset::Loudness);
    stereoPanel.setVisible (preset == rare::ui::LayoutPreset::Full || preset == rare::ui::LayoutPreset::Stereo);
    spectrumPanel.setVisible (preset == rare::ui::LayoutPreset::Full || preset == rare::ui::LayoutPreset::Spectrum || preset == rare::ui::LayoutPreset::Reference);
    referencePanel.setVisible (preset == rare::ui::LayoutPreset::Full || preset == rare::ui::LayoutPreset::Reference);

    resized();
    repaint();
}

bool RareMeterAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    const auto ch = key.getTextCharacter();
    if (ch == 'b' || ch == 'B' || key == juce::KeyPress::tabKey)
    {
        processorRef.setListenReference (! processorRef.getListenReference());
        return true;
    }
    return false;
}

bool RareMeterAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return referencePanel.isInterestedInFileDrag (files);
}

void RareMeterAudioProcessorEditor::filesDropped (const juce::StringArray& files, int, int)
{
    if (! files.isEmpty())
    {
        auto& ref = processorRef.getReferencePlayer();
        ref.loadFileAsync (ref.getActiveSlot(), juce::File (files[0]));
    }
}

void RareMeterAudioProcessorEditor::timerCallback()
{
    auto& refPlayer = processorRef.getReferencePlayer();
    refPlayer.collectGarbageOnMessageThread();

    // Detect auto-reset triggered on audio thread (e.g. DAW restarted from 0:00)
    const uint32_t epoch = processorRef.getResetEpoch();
    if (epoch != lastObservedResetEpoch)
    {
        lastObservedResetEpoch = epoch;
        loudnessPanel.clearHistory();
        stereoPanel.clearHistory();
    }

    // Pull wait-free snapshots
    const auto loudSnap = processorRef.getLatestLoudnessSnapshot();
    const auto stereoSnap = processorRef.getLatestStereoSnapshot();

    // Drain Mix timeline events
    TimelineAudioEvent events[64];
    const size_t nEvents = processorRef.popTimelineEvents (events, 64);
    for (size_t i = 0; i < nEvents; ++i)
    {
        timeline.ingestMixSample (events[i].dawTimeSec,
                                  events[i].minPeak,
                                  events[i].maxPeak,
                                  events[i].momentaryLufs,
                                  events[i].shortTermLufs);
    }

    // Drain Stereo scope FIFO
    rare::dsp::StereoPair scopeBuf[512];
    const size_t nScope = processorRef.getStereoAnalyzer().popScopeSamples (scopeBuf, 512);

    // Run FFT Spectrum on UI thread
    const auto specCfg = processorRef.getSpectrumConfig();
    processorRef.getSpectrumAnalyzer().processPendingOnUiThread (specCfg);

    // Evaluate active Streaming Platform preview on message thread (plain-English text)
    const int platIdx = processorRef.getPlatformIndex();
    const auto& platModel = processorRef.getPlatformModel();
    const auto platEval = platModel.evaluate (platIdx, loudSnap.integratedLufs, loudSnap.hasIntegrated, loudSnap.truePeakMaxDbTP);
    double platTarget = -14.0;
    double platCeiling = -1.0;
    if (platIdx >= 0 && static_cast<size_t> (platIdx) < platModel.getPlatforms().size())
    {
        platTarget = platModel.getPlatforms()[static_cast<size_t> (platIdx)].targetLufs;
        platCeiling = platModel.getPlatforms()[static_cast<size_t> (platIdx)].truePeakCeilingDb;
    }

    topBar.setPlatformState (platIdx, platModel, platEval);

    // Reference slot & playhead-synced side-by-side comparison
    const int activeSlot = refPlayer.getActiveSlot();
    const auto refData = refPlayer.getSlotData (activeSlot);
    const double offsetSec = refPlayer.getOffsetSeconds (activeSlot);
    const double mixDropSec = refPlayer.getMixDropMarker (activeSlot);
    const double refDropSec = refPlayer.getRefDropMarker (activeSlot);

    std::array<bool, 4> loadedFlags {};
    for (int i = 0; i < 4; ++i)
        loadedFlags[static_cast<size_t> (i)] = refPlayer.isSlotLoaded (i);

    timeline.setReferenceData (refData, offsetSec, mixDropSec, refDropSec);
    timeline.setPlayhead (loudSnap.timelineSec, loudSnap.isPlaying, loudSnap.integratedLufs, loudSnap.hasIntegrated);

    loudnessPanel.setAutoResetEnabled (processorRef.getAutoResetOnSongStart());
    loudnessPanel.updateSnapshot (loudSnap, platTarget, platEval.active, platCeiling);

    rare::dsp::ComparisonResult compResult;
    const rare::dsp::ComparisonResult* compPtr = nullptr;
    const std::array<double, 4>* refWidthPtr = nullptr;
    std::array<double, 4> refWidthCopy {};

    if (refData != nullptr)
    {
        const double refTime = loudSnap.timelineSec + offsetSec;
        const auto* refFrame = refData->getFrameAtTime (refTime);

        const auto& refSpecZeroTilt = (refFrame != nullptr) ? refFrame->spectrumDb : refData->averageSpectrumDb;
        refWidthCopy = (refFrame != nullptr) ? refFrame->bandWidth : refData->averageBandWidth;
        refWidthPtr = &refWidthCopy;

        const double matchDb = refPlayer.computeLevelMatchGainDb (
            loudSnap.integratedLufs, loudSnap.hasIntegrated, loudSnap.shortTermLufs,
            processorRef.getLevelMatchMode(), processorRef.getLevelMatchEnabled());

        const double refLufsNow = (refFrame != nullptr && refFrame->shortTermLufs > -70.0)
            ? refFrame->shortTermLufs
            : refData->integratedLufs;

        compResult = rare::dsp::ComparisonEngine::compare (
            processorRef.getSpectrumAnalyzer().getCurrentDb(),
            refSpecZeroTilt,
            specCfg.slopeTiltDbPerOct,
            matchDb,
            stereoSnap.bandWidth,
            refWidthCopy,
            loudSnap.shortTermLufs,
            refLufsNow);
        compPtr = &compResult;
    }

    stereoPanel.updateData (stereoSnap, scopeBuf, nScope, refWidthPtr);
    spectrumPanel.updateData (processorRef.getSpectrumAnalyzer(), compPtr);

    referencePanel.updateState (activeSlot,
                                processorRef.getListenReference(),
                                processorRef.getLevelMatchEnabled(),
                                processorRef.getLevelMatchMode(),
                                offsetSec,
                                mixDropSec,
                                refDropSec,
                                loudSnap.integratedLufs,
                                loudSnap.hasIntegrated,
                                refPlayer.isSlotLoading (activeSlot),
                                refPlayer.getSlotError (activeSlot),
                                refData,
                                loadedFlags);

    repaint();
}

void RareMeterAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (8);
    constexpr int gap = 6;

    // Top Header + Platform Preview Bar
    topBar.setBounds (area.removeFromTop (68));
    area.removeFromTop (gap);

    // Top Timeline Overview (taller in Reference preset)
    const int timelineH = (currentLayout == rare::ui::LayoutPreset::Reference) ? 156 : 118;
    timeline.setBounds (area.removeFromTop (timelineH));
    area.removeFromTop (gap);

    switch (currentLayout)
    {
        case rare::ui::LayoutPreset::Full:
        {
            const int topRowH = static_cast<int> (static_cast<float> (area.getHeight() - gap) * 0.54f);
            auto topRow = area.removeFromTop (topRowH);
            area.removeFromTop (gap);
            auto botRow = area;

            const int leftW = static_cast<int> (static_cast<float> (topRow.getWidth() - gap) * 0.58f);
            loudnessPanel.setBounds (topRow.removeFromLeft (leftW));
            topRow.removeFromLeft (gap);
            stereoPanel.setBounds (topRow);

            const int botLeftW = static_cast<int> (static_cast<float> (botRow.getWidth() - gap) * 0.62f);
            spectrumPanel.setBounds (botRow.removeFromLeft (botLeftW));
            botRow.removeFromLeft (gap);
            referencePanel.setBounds (botRow);
            break;
        }
        case rare::ui::LayoutPreset::Loudness:
            loudnessPanel.setBounds (area);
            break;
        case rare::ui::LayoutPreset::Stereo:
            stereoPanel.setBounds (area);
            break;
        case rare::ui::LayoutPreset::Spectrum:
            spectrumPanel.setBounds (area);
            break;
        case rare::ui::LayoutPreset::Reference:
        {
            const int refW = static_cast<int> (static_cast<float> (area.getWidth() - gap) * 0.40f);
            referencePanel.setBounds (area.removeFromLeft (refW));
            area.removeFromLeft (gap);
            spectrumPanel.setBounds (area);
            break;
        }
    }
}

void RareMeterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (activeTokens.bgCanvas);
}

void RareMeterAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    rare::ui::RareLookAndFeel::drawCrtOverlayIfEnabled (g, getLocalBounds(), activeTokens);
}
