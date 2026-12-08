#include "PluginEditor.h"

RareMeterAudioProcessorEditor::RareMeterAudioProcessorEditor (RareMeterAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setResizable (true, true);
    setResizeLimits (900, 560, 2560, 1600);
    setSize (1160, 720);
}

void RareMeterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff101318));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    g.drawFittedText ("RARE METER", getLocalBounds(), juce::Justification::centred, 1);
}

void RareMeterAudioProcessorEditor::resized()
{
    juce::ignoreUnused (processorRef);
}
