#pragma once

#include "DesignTokens.h"
#include "dsp/ReferencePlayer.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>

namespace rare::ui
{

/**
 * Reference Track & Playhead-Synced A/B Panel (SPEC section 5):
 * - Drag-and-drop WAV/AIFF/FLAC/MP3 + Load/Clear buttons
 * - Up to 4 reference slots
 * - Big click-free A (Mix) / B (Reference) switch
 * - Level Match toggle (Integrated or Live Short-Term) + raw loudness diff readout
 * - Offset nudge buttons & Align Drop workflow (Mark Mix Drop, Mark Ref Drop, Align)
 */
class ReferencePanel : public juce::Component,
                       public juce::FileDragAndDropTarget
{
public:
    ReferencePanel();

    void setTokens (const DesignTokens& newTokens);

    void updateState (int activeSlot,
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
                      const std::array<bool, 4>& slotLoadedFlags);

    // FileDragAndDropTarget
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    std::function<void (int slotIndex)> onSlotSelected;
    std::function<void (const juce::File& file)> onFileDroppedOrChosen;
    std::function<void()> onClearSlot;
    std::function<void (bool listenRef)> onAbToggled;
    std::function<void (bool enabled)> onLevelMatchToggled;
    std::function<void (rare::dsp::LevelMatchMode)> onLevelMatchModeChanged;
    std::function<void (double newOffsetSec)> onOffsetChanged;
    std::function<void()> onMarkMixDrop;
    std::function<void()> onMarkRefDrop;
    std::function<void()> onAlignDrops;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void openFileChooser();

    DesignTokens tokens;
    std::unique_ptr<juce::FileChooser> fileChooser;

    int currentSlot = 0;
    bool listeningRef = false;
    bool levelMatch = true;
    rare::dsp::LevelMatchMode levelMatchMode = rare::dsp::LevelMatchMode::Integrated;
    double offsetSeconds = 0.0;
    double mixDropSeconds = -1.0;
    double refDropSeconds = -1.0;
    double mixIntLufs = -144.0;
    bool mixHasInt = false;
    bool loading = false;
    std::string errorMessage;
    std::shared_ptr<const rare::dsp::ReferenceTrackData> data;
    std::array<bool, 4> loadedFlags { false, false, false, false };
    bool isDragHovering = false;

    std::array<juce::TextButton, 4> slotBtns;
    juce::TextButton loadBtn { "Load..." };
    juce::TextButton clearBtn { "Clear" };

    juce::TextButton abButton { "A : MIX" };
    juce::TextButton levelMatchBtn { "Level Match" };
    juce::ComboBox matchModeBox;

    juce::TextButton nudgeM100 { "-100ms" };
    juce::TextButton nudgeM10 { "-10ms" };
    juce::TextButton nudgeZero { "0" };
    juce::TextButton nudgeP10 { "+10ms" };
    juce::TextButton nudgeP100 { "+100ms" };

    juce::TextButton markMixBtn { "Mark Mix Drop" };
    juce::TextButton markRefBtn { "Mark Ref Drop" };
    juce::TextButton alignDropBtn { "Align Drops" };
};

} // namespace rare::ui
