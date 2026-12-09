#pragma once

#include "PluginProcessor.h"
#include "ui/LoudnessPanel.h"
#include "ui/RareLookAndFeel.h"
#include "ui/ReferencePanel.h"
#include "ui/SpectrumPanel.h"
#include "ui/StereoPanel.h"
#include "ui/TimelineComponent.h"
#include "ui/TopBarComponent.h"

#include <juce_gui_basics/juce_gui_basics.h>

class RareMeterAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      public juce::FileDragAndDropTarget,
                                      private juce::Timer
{
public:
    explicit RareMeterAudioProcessorEditor (RareMeterAudioProcessor&);
    ~RareMeterAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;

    // Global file drag-and-drop onto any part of the window
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    void timerCallback() override;
    void applyTheme (rare::ui::ThemeId theme, bool crtEnabled, rare::ui::EightBitPalette palette, bool sfxEnabled);
    void applyLayoutPreset (rare::ui::LayoutPreset preset);

    RareMeterAudioProcessor& processorRef;
    rare::ui::RareLookAndFeel lookAndFeel;
    rare::ui::DesignTokens activeTokens;

    rare::ui::TopBarComponent topBar;
    rare::ui::TimelineComponent timeline;
    rare::ui::LoudnessPanel loudnessPanel;
    rare::ui::StereoPanel stereoPanel;
    rare::ui::SpectrumPanel spectrumPanel;
    rare::ui::ReferencePanel referencePanel;

    rare::ui::LayoutPreset currentLayout = rare::ui::LayoutPreset::Full;
    uint32_t lastObservedResetEpoch = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareMeterAudioProcessorEditor)
};
