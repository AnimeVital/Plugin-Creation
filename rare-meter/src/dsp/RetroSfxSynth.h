#pragma once

#include "LockFreeRingBuffer.h"
#include <atomic>
#include <cstdint>

namespace rare::dsp
{

enum class RetroSfxId : uint8_t
{
    Click       = 0, // crisp 8-bit pulse blip (buttons, dropdowns)
    SwitchOn    = 1, // ascending 2-note retro chirp (toggle ON, A->B)
    SwitchOff   = 2, // descending 2-note retro chirp (toggle OFF, B->A)
    Theme8Bit   = 3, // iconic 4-note arcade power-up arpeggio (entering 8-Bit mode!)
    RefLoaded   = 4, // happy 3-note coin/load chime
    Reset       = 5, // retro downward sweep
    Snapshot    = 6  // crisp retro camera shutter pulse
};

/**
 * 100% Real-time safe, zero-allocation 8-bit chiptune UI SFX synthesizer.
 * Synthesizes authentic NES/Game Boy 25% pulse-wave blips, chirps, and arpeggios.
 *
 * Audio-thread contract:
 * - Zero heap allocations, zero locks, zero file I/O.
 * - When idle (no active SFX playing), processAdd() returns false immediately
 *   WITHOUT touching the audio buffer, preserving bit-identical pass-through!
 */
class RetroSfxSynth
{
public:
    RetroSfxSynth() = default;

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /** Message/UI thread: enqueue a retro SFX event (lock-free, never blocks). */
    void trigger (RetroSfxId sfx) noexcept;

    /** Audio thread: renders any active retro SFX quietly (-18 dBFS) into stereo/mono buffer.
     *  Returns true if buffer was modified; returns false (bit-identical) if idle.
     */
    bool processAdd (float* const* channelData, int numChannels, int numSamples, bool enabled) noexcept;

    bool isActive() const noexcept { return active; }

private:
    struct Step
    {
        float freqHz = 0.0f;
        float durationSec = 0.0f;
        float duty = 0.25f; // 25% NES pulse duty cycle
    };

    void startSfx (RetroSfxId sfx) noexcept;

    double sampleRate = 48000.0;
    LockFreeSpscQueue<RetroSfxId, 32> queue {};

    bool active = false;
    Step steps[4] {};
    int numSteps = 0;
    int currentStep = 0;
    int stepSamplesRemaining = 0;
    int stepTotalSamples = 1;
    double phase = 0.0;
};

} // namespace rare::dsp
