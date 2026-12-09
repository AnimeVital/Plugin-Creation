#include "RetroSfxSynth.h"
#include <algorithm>
#include <cmath>

namespace rare::dsp
{

void RetroSfxSynth::prepare (double newSampleRate) noexcept
{
    sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
    reset();
}

void RetroSfxSynth::reset() noexcept
{
    queue.reset();
    active = false;
    numSteps = 0;
    currentStep = 0;
    stepSamplesRemaining = 0;
    phase = 0.0;
}

void RetroSfxSynth::trigger (RetroSfxId sfx) noexcept
{
    queue.push (sfx);
}

void RetroSfxSynth::startSfx (RetroSfxId sfx) noexcept
{
    phase = 0.0;
    currentStep = 0;

    switch (sfx)
    {
        case RetroSfxId::Click:
            numSteps = 1;
            steps[0] = { 1046.5f, 0.028f, 0.25f }; // crisp C6 blip
            break;

        case RetroSfxId::SwitchOn:
            numSteps = 2;
            steps[0] = { 659.25f, 0.032f, 0.25f }; // E5
            steps[1] = { 987.77f, 0.045f, 0.25f }; // B5
            break;

        case RetroSfxId::SwitchOff:
            numSteps = 2;
            steps[0] = { 880.0f,  0.032f, 0.25f }; // A5
            steps[1] = { 523.25f, 0.045f, 0.25f }; // C5
            break;

        case RetroSfxId::Theme8Bit:
            // Classic 4-note arcade power-up arpeggio (C5 -> E5 -> G5 -> C6)
            numSteps = 4;
            steps[0] = { 523.25f, 0.036f, 0.25f };
            steps[1] = { 659.25f, 0.036f, 0.25f };
            steps[2] = { 783.99f, 0.036f, 0.25f };
            steps[3] = { 1046.5f, 0.085f, 0.50f };
            break;

        case RetroSfxId::RefLoaded:
            // Classic 8-bit coin/pickup chime (B5 -> E6)
            numSteps = 2;
            steps[0] = { 987.77f,  0.045f, 0.25f };
            steps[1] = { 1318.51f, 0.110f, 0.25f };
            break;

        case RetroSfxId::Reset:
            numSteps = 3;
            steps[0] = { 783.99f, 0.028f, 0.50f };
            steps[1] = { 587.33f, 0.028f, 0.50f };
            steps[2] = { 392.00f, 0.055f, 0.50f };
            break;

        case RetroSfxId::Snapshot:
            numSteps = 2;
            steps[0] = { 1567.98f, 0.022f, 0.125f }; // crisp 12.5% NES pulse snap
            steps[1] = { 2093.00f, 0.038f, 0.25f };
            break;
    }

    stepTotalSamples = std::max (1, static_cast<int> (std::llround (static_cast<double> (steps[0].durationSec) * sampleRate)));
    stepSamplesRemaining = stepTotalSamples;
    active = true;
}

bool RetroSfxSynth::processAdd (float* const* channelData, int numChannels, int numSamples, bool enabled) noexcept
{
    if (! enabled)
    {
        // Drain any queued events silently without modifying audio
        RetroSfxId dummy {};
        while (queue.pop (dummy)) {}
        active = false;
        return false;
    }

    // Pop the latest queued SFX event (if user clicks rapidly, play the freshest one)
    RetroSfxId nextSfx {};
    bool gotEvent = false;
    while (queue.pop (nextSfx))
        gotEvent = true;

    if (gotEvent)
        startSfx (nextSfx);

    if (! active || channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        return false; // Bit-identical pass-through!

    // Polite -18 dBFS retro UI volume so it feels crisp without ever startling mastering ears
    constexpr float kGain = 0.12f;

    float* outL = channelData[0];
    float* outR = (numChannels > 1) ? channelData[1] : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        if (! active)
            break;

        const auto& st = steps[currentStep];
        const double phaseInc = static_cast<double> (st.freqHz) / sampleRate;
        phase += phaseInc;
        if (phase >= 1.0)
            phase -= 1.0;

        // Authentic NES/Game Boy pulse wave with gentle attack/release envelope to avoid DC pops
        const float rawPulse = (phase < static_cast<double> (st.duty)) ? 1.0f : -1.0f;
        const float progress = 1.0f - (static_cast<float> (stepSamplesRemaining) / static_cast<float> (stepTotalSamples));
        const float attack = std::min (1.0f, progress * 12.0f);
        const float release = std::min (1.0f, (1.0f - progress) * 4.5f);
        const float sample = rawPulse * kGain * attack * release;

        outL[i] += sample;
        if (outR != nullptr)
            outR[i] += sample;

        if (--stepSamplesRemaining <= 0)
        {
            ++currentStep;
            if (currentStep >= numSteps)
            {
                active = false;
            }
            else
            {
                stepTotalSamples = std::max (1, static_cast<int> (std::llround (static_cast<double> (steps[currentStep].durationSec) * sampleRate)));
                stepSamplesRemaining = stepTotalSamples;
            }
        }
    }

    return true;
}

} // namespace rare::dsp
