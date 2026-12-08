#pragma once

#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

class RareMeterAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit RareMeterAudioProcessorEditor (RareMeterAudioProcessor&);
    ~RareMeterAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    RareMeterAudioProcessor& processorRef;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareMeterAudioProcessorEditor)
};
