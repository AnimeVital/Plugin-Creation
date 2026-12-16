#pragma once

#include "RareDspCore.h"
#include <vector>
#include <algorithm>
#include <cmath>

namespace rare::dsp
{

/**
 * Shared stereo modulated fractional delay line (4-point cubic Hermite interpolation).
 * Reused by Rare Vinyl (Wow/Flutter), Rare Tape (Wow/Flutter), and Rare Wobble (Drift/Wow/Flutter/Spread).
 */
class ModulatedDelay
{
public:
    void prepare (double sampleRate, int maxChannels = 2, double maxDelayMs = 60.0)
    {
        sr = std::max (8000.0, sampleRate);
        const int maxSamples = static_cast<int> (std::ceil (sr * (maxDelayMs * 0.001))) + 16;
        bufSize = 1;
        while (bufSize < maxSamples)
            bufSize <<= 1;
        mask = bufSize - 1;

        buffers.assign (static_cast<size_t> (std::max (1, maxChannels)), std::vector<float> (static_cast<size_t> (bufSize), 0.0f));
        writePos = 0;
        wowPhaseL = 0.0;
        wowPhaseR = 1.7;
        flutterPhaseL = 0.0;
        flutterPhaseR = 2.4;
        driftL = 0.0f;
        driftR = 0.0f;
        driftTargetL = 0.0f;
        driftTargetR = 0.0f;
        rng.reset (seed);
    }

    void reset (uint64_t newSeed = 0) noexcept
    {
        if (newSeed != 0)
            seed = newSeed;
        for (auto& ch : buffers)
            std::fill (ch.begin(), ch.end(), 0.0f);
        writePos = 0;
        wowPhaseL = 0.0;
        wowPhaseR = 1.7;
        flutterPhaseL = 0.0;
        flutterPhaseR = 2.4;
        driftL = 0.0f;
        driftR = 0.0f;
        rng.reset (seed);
    }

    struct Params
    {
        float drift = 0.0f;        // 0..1
        float wow = 0.0f;          // 0..1
        float flutter = 0.0f;      // 0..1
        float rateScale = 1.0f;    // 0.25..4.0
        float depth = 1.0f;        // 0..1
        float randomness = 0.35f;  // 0..1
        float stereoSpread = 0.0f; // 0..1
    };

    // Process one stereo (or mono) frame; returns current L/R delay offset in ms for UI visualization.
    inline void processFrame (float& left, float& right, const Params& p, float* outModL = nullptr, float* outModR = nullptr) noexcept
    {
        constexpr double twoPi = 6.28318530717958647692;
        const float activeDepth = p.depth * (p.drift + p.wow + p.flutter);

        // Always write to buffer so enabling modulation is click-free
        buffers[0][static_cast<size_t> (writePos)] = left;
        if (buffers.size() > 1)
            buffers[1][static_cast<size_t> (writePos)] = right;

        if (activeDepth < 1e-5f)
        {
            writePos = (writePos + 1) & mask;
            if (outModL) *outModL = 0.0f;
            if (outModR) *outModR = 0.0f;
            return;
        }

        // Smooth random drift walk
        const float driftAlpha = static_cast<float> (1.0 - std::exp (-twoPi * (0.25 * p.rateScale) / sr));
        if ((writePos & 255) == 0)
        {
            driftTargetL = rng.nextBipolar();
            driftTargetR = rng.nextBipolar();
        }
        driftL += driftAlpha * (driftTargetL - driftL);
        driftR += driftAlpha * (driftTargetR - driftR);

        const double wowInc = twoPi * (0.65 * p.rateScale) / sr;
        const double flutInc = twoPi * (7.8 * p.rateScale) / sr;
        wowPhaseL += wowInc * (1.0 + 0.15 * p.randomness * driftL);
        wowPhaseR += wowInc * (1.0 + 0.15 * p.randomness * driftR);
        flutterPhaseL += flutInc;
        flutterPhaseR += flutInc * 1.07;

        if (wowPhaseL > twoPi) wowPhaseL -= twoPi;
        if (wowPhaseR > twoPi) wowPhaseR -= twoPi;
        if (flutterPhaseL > twoPi) flutterPhaseL -= twoPi;
        if (flutterPhaseR > twoPi) flutterPhaseR -= twoPi;

        const float modL = p.depth * (
            p.drift * 7.5f * driftL +
            p.wow * 5.0f * static_cast<float> (std::sin (wowPhaseL)) +
            p.flutter * 0.85f * static_cast<float> (std::sin (flutterPhaseL))
        );
        const float modRIndep = p.depth * (
            p.drift * 7.5f * driftR +
            p.wow * 5.0f * static_cast<float> (std::sin (wowPhaseR)) +
            p.flutter * 0.85f * static_cast<float> (std::sin (flutterPhaseR))
        );
        const float modR = modL + p.stereoSpread * (modRIndep - modL);

        const float centerMs = 14.0f;
        const float delaySamplesL = std::clamp ((centerMs + modL) * 0.001f * static_cast<float> (sr), 2.0f, static_cast<float> (bufSize - 4));
        const float delaySamplesR = std::clamp ((centerMs + modR) * 0.001f * static_cast<float> (sr), 2.0f, static_cast<float> (bufSize - 4));

        left = readHermite (0, delaySamplesL);
        if (buffers.size() > 1)
            right = readHermite (1, delaySamplesR);
        else
            right = left;

        writePos = (writePos + 1) & mask;
        if (outModL) *outModL = modL;
        if (outModR) *outModR = modR;
    }

private:
    inline float readHermite (size_t ch, float delaySamples) const noexcept
    {
        const float readIdx = static_cast<float> (writePos) - delaySamples;
        const int i0 = static_cast<int> (std::floor (readIdx));
        const float frac = readIdx - static_cast<float> (i0);

        const auto& b = buffers[ch];
        const float y0 = b[static_cast<size_t> ((i0 - 1) & mask)];
        const float y1 = b[static_cast<size_t> (i0 & mask)];
        const float y2 = b[static_cast<size_t> ((i0 + 1) & mask)];
        const float y3 = b[static_cast<size_t> ((i0 + 2) & mask)];

        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

    double sr = 48000.0;
    int bufSize = 4096;
    int mask = 4095;
    int writePos = 0;
    uint64_t seed = 0x8B17A4F2C19E3D01ULL;
    SeededRng rng;
    std::vector<std::vector<float>> buffers;
    double wowPhaseL = 0.0, wowPhaseR = 1.7;
    double flutterPhaseL = 0.0, flutterPhaseR = 2.4;
    float driftL = 0.0f, driftR = 0.0f;
    float driftTargetL = 0.0f, driftTargetR = 0.0f;
};

} // namespace rare::dsp
