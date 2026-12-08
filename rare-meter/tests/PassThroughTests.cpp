#include <catch2/catch_test_macros.hpp>
#include "plugin/PluginProcessor.h"
#include <cmath>
#include <cstring>
#include <vector>

TEST_CASE ("AudioProcessor pass-through is bit-identical for stereo and mono", "[passthrough]")
{
    for (int numChannels : { 1, 2 })
    {
        RareMeterAudioProcessor processor;
        const auto layout = (numChannels == 1)
            ? juce::AudioChannelSet::mono()
            : juce::AudioChannelSet::stereo();

        juce::AudioProcessor::BusesLayout buses;
        buses.inputBuses.add (layout);
        buses.outputBuses.add (layout);
        REQUIRE (processor.setBusesLayout (buses));

        for (double sampleRate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            processor.prepareToPlay (sampleRate, 512);

            for (int blockSize : { 1, 37, 128, 256, 512 })
            {
                juce::AudioBuffer<float> buffer (numChannels, blockSize);
                std::vector<std::vector<float>> reference (static_cast<size_t> (numChannels),
                                                           std::vector<float> (static_cast<size_t> (blockSize)));

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    auto* ptr = buffer.getWritePointer (ch);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        const float sample = 0.75f * std::sin (2.0f * 3.14159265f * (440.0f + 110.0f * ch) * static_cast<float> (i) / static_cast<float> (sampleRate));
                        ptr[i] = sample;
                        reference[static_cast<size_t> (ch)][static_cast<size_t> (i)] = sample;
                    }
                }

                juce::MidiBuffer midi;
                processor.processBlock (buffer, midi);

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const auto* out = buffer.getReadPointer (ch);
                    const auto* ref = reference[static_cast<size_t> (ch)].data();
                    REQUIRE (std::memcmp (out, ref, static_cast<size_t> (blockSize) * sizeof (float)) == 0);
                }
            }
        }
    }
}
