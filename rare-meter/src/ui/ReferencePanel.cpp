#include "ReferencePanel.h"
#include "RareLookAndFeel.h"
#include "themes/ModernTheme.h"
#include <cmath>

namespace rare::ui
{

namespace
{
juce::String fmtTimestamp (double sec)
{
    if (sec < 0.0) return "--";
    const int m = static_cast<int> (sec) / 60;
    const double s = sec - static_cast<double> (m * 60);
    return juce::String (m) + ":" + juce::String (s, 1).paddedLeft ('0', 4);
}
} // namespace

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
    matchModeBox.addItem ("Live ST", 2);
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
    abButton.setColour (juce::TextButton::buttonColourId, tokens.accentPrimary.withAlpha (0.28f));
    alignDropBtn.setColour (juce::TextButton::buttonColourId, tokens.accentPreview.withAlpha (0.24f));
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

    markMixBtn.setButtonText (mixDropSeconds >= 0.0 ? ("Mix " + fmtTimestamp (mixDropSeconds)) : "Mark Mix Drop");
    markRefBtn.setButtonText (refDropSeconds >= 0.0 ? ("Ref " + fmtTimestamp (refDropSeconds)) : "Mark Ref Drop");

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

    // Tactile A/B + Level Match row
    auto abRow = area.removeFromTop (32);
    abButton.setBounds (abRow.removeFromLeft (std::min (194, abRow.getWidth() / 2)));
    abRow.removeFromLeft (6);
    levelMatchBtn.setBounds (abRow.removeFromLeft (92));
    abRow.removeFromLeft (4);
    matchModeBox.setBounds (abRow);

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
    RareLookAndFeel::drawPanelFrame (g, getLocalBounds().toFloat(), tokens, listeningRef || isDragHovering, tokens.accentReference);

    auto area = getLocalBounds().reduced (10, 6);
    auto header = area.removeFromTop (22);
    g.setColour (listeningRef ? tokens.accentReference : tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.sectionTitleSize, true));
    g.drawText ("REFERENCE A/B  |  SYNC", header.withTrimmedRight (214), juce::Justification::centredLeft);

    area.removeFromTop (44);
    area.removeFromBottom (56);

    if (area.getHeight() < 34)
        return;

    auto card = area.toFloat();
    if (isDragHovering)
    {
        g.setColour (tokens.accentReference.withAlpha (0.22f));
        g.fillRect (card);
        g.setColour (tokens.accentReference);
        g.drawRect (card, 2.0f);
    }
    else
    {
        RareLookAndFeel::drawInstrumentWell (g, card, tokens);
    }

    auto inner = area.reduced (8, 6);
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
        g.drawFittedText ("Drop WAV / AIFF / FLAC / MP3 here  |  Slot " + juce::String (currentSlot + 1),
                          inner, juce::Justification::centred, 2);
        return;
    }

    // 1. Track title + duration pill
    auto titleRow = inner.removeFromTop (18);
    const int mins = static_cast<int> (data->durationSec) / 60;
    const int secs = static_cast<int> (data->durationSec) % 60;
    auto durPill = titleRow.removeFromRight (52).toFloat();
    g.setColour (tokens.accentReference.withAlpha (0.18f));
    if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (durPill, 3.0f);
    else g.fillRect (durPill);
    g.setColour (tokens.accentReference);
    g.setFont (tokens.makeNumericFont (9.5f, true));
    g.drawText (juce::String (mins) + ":" + juce::String (secs).paddedLeft ('0', 2), durPill.toNearestInt(), juce::Justification::centred);

    g.setColour (tokens.textPrimary);
    g.setFont (tokens.makeFont (tokens.bodySize, true));
    g.drawFittedText (juce::String (data->displayName), titleRow.withTrimmedRight (6), juce::Justification::centredLeft, 1);

    inner.removeFromTop (6);

    // 2. Three rich telemetry mini-cards: INT LUFS | LRA | TRUE PEAK | OFFSET
    auto statsRow = inner.removeFromTop (std::min (42, std::max (28, inner.getHeight() - 24)));
    const int sw = (statsRow.getWidth() - 12) / 4;

    auto drawMiniChip = [&] (juce::Rectangle<int> box, const juce::String& lbl, const juce::String& val, juce::Colour col)
    {
        auto bf = box.toFloat();
        g.setColour (tokens.bgPanelElevated.withAlpha (0.85f));
        if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (bf, 4.0f);
        else g.fillRect (bf);
        g.setColour (col.withAlpha (0.65f));
        g.fillRect (bf.getX(), bf.getY(), bf.getWidth(), 2.0f);

        auto in = box.reduced (5, 3);
        g.setColour (tokens.textMuted);
        g.setFont (tokens.makeFont (8.0f, true));
        g.drawText (lbl, in.removeFromTop (10), juce::Justification::centredLeft);

        g.setColour (col);
        g.setFont (tokens.makeNumericFont (11.5f, true));
        g.drawFittedText (val, in, juce::Justification::centredLeft, 1);
    };

    drawMiniChip (statsRow.removeFromLeft (sw), "INT LUFS", juce::String (data->integratedLufs, 1), tokens.accentReference);
    statsRow.removeFromLeft (4);
    drawMiniChip (statsRow.removeFromLeft (sw), "LRA", juce::String (data->loudnessRangeLu, 1) + " LU", tokens.textPrimary);
    statsRow.removeFromLeft (4);
    drawMiniChip (statsRow.removeFromLeft (sw), "TRUE PK", juce::String (data->truePeakDbTP, 1), data->truePeakDbTP > 0.0 ? tokens.meterClip : tokens.meterSafe);
    statsRow.removeFromLeft (4);
    drawMiniChip (statsRow, "OFFSET", (offsetSeconds >= 0.0 ? "+" : "") + juce::String (offsetSeconds, 2) + "s", tokens.accentPrimary);

    inner.removeFromTop (5);

    // 3. Loudness delta status banner at bottom of card
    if (mixHasInt && data->hasIntegrated && inner.getHeight() >= 14)
    {
        const double rawDiff = data->integratedLufs - mixIntLufs;
        juce::String diffMsg;
        if (std::abs (rawDiff) < 0.1)
            diffMsg = "Ref & Mix matched in loudness";
        else if (rawDiff > 0.0)
            diffMsg = "Ref is +" + juce::String (rawDiff, 1) + " LU louder  |  " + (levelMatch ? "LEVEL MATCHED" : "RAW LEVEL");
        else
            diffMsg = "Ref is " + juce::String (rawDiff, 1) + " LU quieter  |  " + (levelMatch ? "LEVEL MATCHED" : "RAW LEVEL");

        const auto barCol = levelMatch ? tokens.meterSafe : tokens.accentPreview;
        auto bar = inner.toFloat();
        g.setColour (barCol.withAlpha (0.14f));
        if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (bar, 4.0f);
        else g.fillRect (bar);
        g.setColour (barCol);
        g.setFont (tokens.makeFont (tokens.captionSize, true));
        g.drawFittedText (diffMsg, inner.reduced (6, 0), juce::Justification::centredLeft, 1);
    }
}

} // namespace rare::ui
