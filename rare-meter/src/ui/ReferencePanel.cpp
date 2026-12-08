#include "ReferencePanel.h"
#include "RareLookAndFeel.h"
#include "themes/ModernTheme.h"
#include <cmath>

namespace rare::ui
{

ReferencePanel::ReferencePanel()
{
    tokens = makeModernTheme();

    for (int i = 0; i < 4; ++i)
    {
        auto& b = slotBtns[static_cast<size_t> (i)];
        b.setButtonText (juce::String (i + 1));
        b.setClickingTogglesState (false);
        b.onClick = [this, i]
        {
            if (onSlotSelected)
                onSlotSelected (i);
        };
        addAndMakeVisible (b);
    }

    loadBtn.onClick = [this] { openFileChooser(); };
    addAndMakeVisible (loadBtn);

    clearBtn.onClick = [this]
    {
        if (onClearSlot) onClearSlot();
    };
    addAndMakeVisible (clearBtn);

    abButton.setClickingTogglesState (true);
    abButton.onClick = [this]
    {
        if (onAbToggled) onAbToggled (abButton.getToggleState());
    };
    addAndMakeVisible (abButton);

    levelMatchBtn.setClickingTogglesState (true);
    levelMatchBtn.setToggleState (true, juce::dontSendNotification);
    levelMatchBtn.onClick = [this]
    {
        if (onLevelMatchToggled) onLevelMatchToggled (levelMatchBtn.getToggleState());
    };
    addAndMakeVisible (levelMatchBtn);

    matchModeBox.addItem ("Integrated", 1);
    matchModeBox.addItem ("Live Short-Term", 2);
    matchModeBox.setSelectedId (1, juce::dontSendNotification);
    matchModeBox.onChange = [this]
    {
        const auto m = (matchModeBox.getSelectedId() == 2)
            ? rare::dsp::LevelMatchMode::ShortTermLive
            : rare::dsp::LevelMatchMode::Integrated;
        if (onLevelMatchModeChanged) onLevelMatchModeChanged (m);
    };
    addAndMakeVisible (matchModeBox);

    auto wireNudge = [this] (juce::TextButton& btn, double deltaSec, bool resetZero)
    {
        btn.onClick = [this, deltaSec, resetZero]
        {
            const double next = resetZero ? 0.0 : (offsetSeconds + deltaSec);
            if (onOffsetChanged) onOffsetChanged (next);
        };
        addAndMakeVisible (btn);
    };

    wireNudge (nudgeM100, -0.100, false);
    wireNudge (nudgeM10,  -0.010, false);
    wireNudge (nudgeZero,  0.0,   true);
    wireNudge (nudgeP10,   0.010, false);
    wireNudge (nudgeP100,  0.100, false);

    markMixBtn.onClick = [this] { if (onMarkMixDrop) onMarkMixDrop(); };
    markRefBtn.onClick = [this] { if (onMarkRefDrop) onMarkRefDrop(); };
    alignDropBtn.onClick = [this] { if (onAlignDrops) onAlignDrops(); };
    addAndMakeVisible (markMixBtn);
    addAndMakeVisible (markRefBtn);
    addAndMakeVisible (alignDropBtn);
}

void ReferencePanel::setTokens (const DesignTokens& newTokens)
{
    tokens = newTokens;
    abButton.setColour (juce::TextButton::buttonOnColourId, tokens.accentReference);
    abButton.setColour (juce::TextButton::buttonColourId, tokens.accentPrimary.withAlpha (0.25f));
    repaint();
}

void ReferencePanel::openFileChooser()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Load Reference Audio Track",
        juce::File::getSpecialLocation (juce::File::userMusicDirectory),
        "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");

    const auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    fileChooser->launchAsync (chooserFlags, [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f.existsAsFile() && onFileDroppedOrChosen)
            onFileDroppedOrChosen (f);
    });
}

void ReferencePanel::updateState (int activeSlot,
                                  bool listenRef,
                                  bool levelMatchOn,
                                  rare::dsp::LevelMatchMode matchMode,
                                  double offsetSec,
                                  double mixDropSec,
                                  double refDropSec,
                                  double mixIntegratedLufs,
                                  bool mixHasIntegrated,
                                  bool slotLoading,
                                  const std::string& slotError,
                                  std::shared_ptr<const rare::dsp::ReferenceTrackData> trackData,
                                  const std::array<bool, 4>& slotLoadedFlags)
{
    currentSlot = activeSlot;
    listeningRef = listenRef;
    levelMatch = levelMatchOn;
    levelMatchMode = matchMode;
    offsetSeconds = offsetSec;
    mixDropSeconds = mixDropSec;
    refDropSeconds = refDropSec;
    mixIntLufs = mixIntegratedLufs;
    mixHasInt = mixHasIntegrated;
    loading = slotLoading;
    errorMessage = slotError;
    data = std::move (trackData);
    loadedFlags = slotLoadedFlags;

    abButton.setToggleState (listeningRef, juce::dontSendNotification);
    abButton.setButtonText (listeningRef ? "B : REFERENCE  [B]" : "A : YOUR MIX  [B]");

    levelMatchBtn.setToggleState (levelMatch, juce::dontSendNotification);
    matchModeBox.setSelectedId (matchMode == rare::dsp::LevelMatchMode::ShortTermLive ? 2 : 1, juce::dontSendNotification);

    for (int i = 0; i < 4; ++i)
    {
        auto& b = slotBtns[static_cast<size_t> (i)];
        b.setToggleState (i == currentSlot, juce::dontSendNotification);
        b.setColour (juce::TextButton::buttonOnColourId, tokens.accentReference);
        b.setButtonText (loadedFlags[static_cast<size_t> (i)] ? (juce::String (i + 1) + "*") : juce::String (i + 1));
    }
}

bool ReferencePanel::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        const auto ext = juce::File (f).getFileExtension().toLowerCase();
        if (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".mp3" || ext == ".ogg")
            return true;
    }
    return false;
}

void ReferencePanel::fileDragEnter (const juce::StringArray&, int, int)
{
    isDragHovering = true;
    repaint();
}

void ReferencePanel::fileDragExit (const juce::StringArray&)
{
    isDragHovering = false;
    repaint();
}

void ReferencePanel::filesDropped (const juce::StringArray& files, int, int)
{
    isDragHovering = false;
    if (! files.isEmpty() && onFileDroppedOrChosen)
        onFileDroppedOrChosen (juce::File (files[0]));
    repaint();
}

void ReferencePanel::resized()
{
    auto area = getLocalBounds().reduced (10, 6);
    auto top = area.removeFromTop (22);

    clearBtn.setBounds (top.removeFromRight (44));
    top.removeFromRight (4);
    loadBtn.setBounds (top.removeFromRight (56));
    top.removeFromRight (6);
    for (int i = 3; i >= 0; --i)
    {
        slotBtns[static_cast<size_t> (i)].setBounds (top.removeFromRight (24));
        top.removeFromRight (2);
    }

    area.removeFromTop (6);

    // Big A/B + Level Match row
    auto abRow = area.removeFromTop (32);
    abButton.setBounds (abRow.removeFromLeft (std::min (190, abRow.getWidth() / 2)));
    abRow.removeFromLeft (8);
    levelMatchBtn.setBounds (abRow.removeFromLeft (92));
    abRow.removeFromLeft (6);
    matchModeBox.setBounds (abRow.removeFromLeft (std::min (120, abRow.getWidth())));

    area.removeFromTop (6);

    // Bottom rows: Offset nudge + Align Drop controls
    auto alignRow = area.removeFromBottom (24);
    const int alignW = (alignRow.getWidth() - 8) / 3;
    markMixBtn.setBounds (alignRow.removeFromLeft (alignW));
    alignRow.removeFromLeft (4);
    markRefBtn.setBounds (alignRow.removeFromLeft (alignW));
    alignRow.removeFromLeft (4);
    alignDropBtn.setBounds (alignRow);

    area.removeFromBottom (4);

    auto nudgeRow = area.removeFromBottom (22);
    const int nw = (nudgeRow.getWidth() - 16) / 5;
    nudgeM100.setBounds (nudgeRow.removeFromLeft (nw));
    nudgeRow.removeFromLeft (4);
    nudgeM10.setBounds (nudgeRow.removeFromLeft (nw));
    nudgeRow.removeFromLeft (4);
    nudgeZero.setBounds (nudgeRow.removeFromLeft (nw));
    nudgeRow.removeFromLeft (4);
    nudgeP10.setBounds (nudgeRow.removeFromLeft (nw));
    nudgeRow.removeFromLeft (4);
    nudgeP100.setBounds (nudgeRow);
}

void ReferencePanel::paint (juce::Graphics& g)
{
    RareLookAndFeel::drawPanelFrame (g, getLocalBounds().toFloat(), tokens, listeningRef || isDragHovering);

    auto area = getLocalBounds().reduced (10, 6);
    auto header = area.removeFromTop (22);
    g.setColour (listeningRef ? tokens.accentReference : tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.sectionTitleSize, true));
    g.drawText ("REFERENCE A/B (PLAYHEAD SYNC)", header.withTrimmedRight (210), juce::Justification::centredLeft);

    // Info card in the middle between A/B row and Offset buttons
    area.removeFromTop (44);
    area.removeFromBottom (56);

    if (area.getHeight() < 24)
        return;

    auto card = area.toFloat();
    g.setColour (isDragHovering ? tokens.accentReference.withAlpha (0.20f) : tokens.bgMeterWell);
    if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (card, 5.0f);
    else g.fillRect (card);
    g.setColour (isDragHovering ? tokens.accentReference : tokens.border);
    g.drawRect (card, 1.0f);

    auto inner = area.reduced (8, 4);
    if (loading)
    {
        g.setColour (tokens.accentPrimary);
        g.setFont (tokens.makeFont (tokens.bodySize, true));
        g.drawText ("Analyzing reference track in background...", inner, juce::Justification::centred);
        return;
    }

    if (! errorMessage.empty())
    {
        g.setColour (tokens.meterClip);
        g.setFont (tokens.makeFont (tokens.captionSize, true));
        g.drawFittedText (juce::String (errorMessage), inner, juce::Justification::centred, 2);
        return;
    }

    if (data == nullptr)
    {
        g.setColour (tokens.textMuted);
        g.setFont (tokens.makeFont (tokens.bodySize, false));
        g.drawFittedText ("Drop WAV / AIFF / FLAC / MP3 here (Slot " + juce::String (currentSlot + 1) + ")",
                          inner, juce::Justification::centred, 2);
        return;
    }

    // Show analyzed track stats + raw loudness difference
    g.setColour (tokens.textPrimary);
    g.setFont (tokens.makeFont (tokens.bodySize, true));
    const int mins = static_cast<int> (data->durationSec) / 60;
    const int secs = static_cast<int> (data->durationSec) % 60;
    g.drawText (juce::String (data->displayName) + "  (" + juce::String (mins) + ":" + juce::String (secs).paddedLeft ('0', 2) + ")",
                inner.removeFromTop (16), juce::Justification::centredLeft);

    g.setColour (tokens.accentReference);
    g.setFont (tokens.makeNumericFont (tokens.captionSize, true));
    juce::String stats = "I: " + juce::String (data->integratedLufs, 1) + " LUFS   "
                       + "LRA: " + juce::String (data->loudnessRangeLu, 1) + " LU   "
                       + "TP: " + juce::String (data->truePeakDbTP, 1) + " dBTP   "
                       + "Offset: " + juce::String (offsetSeconds >= 0.0 ? "+" : "") + juce::String (offsetSeconds, 2) + "s";
    g.drawText (stats, inner.removeFromTop (15), juce::Justification::centredLeft);

    if (mixHasInt && data->hasIntegrated)
    {
        const double rawDiff = data->integratedLufs - mixIntLufs;
        juce::String diffMsg;
        if (std::abs (rawDiff) < 0.1)
            diffMsg = "Reference & Mix have equal loudness";
        else if (rawDiff > 0.0)
            diffMsg = "Reference is " + juce::String (rawDiff, 1) + " LU louder" + (levelMatch ? " (Level Matched)" : " (Raw)");
        else
            diffMsg = "Reference is " + juce::String (-rawDiff, 1) + " LU quieter" + (levelMatch ? " (Level Matched)" : " (Raw)");

        g.setColour (levelMatch ? tokens.meterSafe : tokens.accentPreview);
        g.setFont (tokens.makeFont (tokens.captionSize, true));
        g.drawText (diffMsg, inner, juce::Justification::centredLeft);
    }
}

} // namespace rare::ui
