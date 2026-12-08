#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "dsp/KWeightingFilter.h"
#include "dsp/TruePeakMeter.h"
#include "dsp/LoudnessEngine.h"

#include <cmath>
#include <numbers>
#include <vector>

using Catch::Approx;
using namespace rare::dsp;

namespace
{
std::vector<float> makeSine (double freqHz, double sampleRate, double durationSec, double peakAmplitude, double phaseRad = 0.0)
{
    const size_t n = static_cast<size_t> (std::llround (sampleRate * durationSec));
    std::vector<float> buf (n);
    const double omega = 2.0 * std::numbers::pi * freqHz / sampleRate;
    for (size_t i = 0; i < n; ++i)
        buf[i] = static_cast<float> (peakAmplitude * std::sin (omega * static_cast<double> (i) + phaseRad));
    return buf;
}

double dbToLinear (double db)
{
    return std::pow (10.0, db / 20.0);
}

void feedStereoVariableBlocks (LoudnessEngine& engine, const std::vector<float>& left, const std::vector<float>& right)
{
    const int blockSizes[] = { 1, 17, 64, 128, 256, 513, 1024 };
    size_t pos = 0;
    size_t bIdx = 0;
    const size_t total = left.size();

    while (pos < total)
    {
        const size_t chunk = std::min (static_cast<size_t> (blockSizes[bIdx % 7]), total - pos);
        const float* ptrs[2] = { left.data() + pos, right.data() + pos };
        engine.process (ptrs, 2, static_cast<int> (chunk));
        pos += chunk;
        ++bIdx;
    }
}

void feedStereoConstant (LoudnessEngine& engine, double sampleRate, double durationSec, double freqHz, double peakDb)
{
    auto sig = makeSine (freqHz, sampleRate, durationSec, dbToLinear (peakDb));
    feedStereoVariableBlocks (engine, sig, sig);
}
} // namespace

TEST_CASE ("ITU-R BS.1770-4 K-weighting coefficients match Table 1 & 2 at 48 kHz", "[loudness][kweight]")
{
    KWeightingFilter::BiquadCoeffs s1, s2;
    KWeightingFilter::computeCoefficients (48000.0, s1, s2);

    REQUIRE (s1.b0 == Approx (1.53512485958697).margin (1e-12));
    REQUIRE (s1.b1 == Approx (-2.69169618940638).margin (1e-12));
    REQUIRE (s1.b2 == Approx (1.19839281085285).margin (1e-12));
    REQUIRE (s1.a1 == Approx (-1.69065929318241).margin (1e-12));
    REQUIRE (s1.a2 == Approx (0.73248077421585).margin (1e-12));

    REQUIRE (s2.b0 == Approx (1.0).margin (1e-12));
    REQUIRE (s2.b1 == Approx (-2.0).margin (1e-12));
    REQUIRE (s2.b2 == Approx (1.0).margin (1e-12));
    REQUIRE (s2.a1 == Approx (-1.99004745483398).margin (1e-12));
    REQUIRE (s2.a2 == Approx (0.99007225036621).margin (1e-12));
}

TEST_CASE ("EBU Tech 3341 Cases 1 & 2: Stereo 997 Hz steady levels across sample rates", "[loudness][ebu3341]")
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        for (double targetLufs : { -23.0, -33.0, -14.0 })
        {
            LoudnessEngine engine;
            engine.prepare (fs, 2);
            // Dual-mono stereo sine at peakDb = targetLufs gives sum(G_i * z_i) = 10^(targetLufs/10)
            feedStereoConstant (engine, fs, 6.0, 997.0, targetLufs);

            REQUIRE (engine.getMomentaryLufs() == Approx (targetLufs).margin (0.1));
            REQUIRE (engine.getShortTermLufs() == Approx (targetLufs).margin (0.1));
            REQUIRE (engine.getIntegratedLufs() == Approx (targetLufs).margin (0.1));
        }
    }
}

TEST_CASE ("Mono 997 Hz sine measures exact BS.1770-4 loudness", "[loudness][mono]")
{
    LoudnessEngine engine;
    engine.prepare (48000.0, 1);

    // Single-channel 997 Hz sine at -23 dBFS RMS -> peak = -23 + 3.0103 = -19.9897 dBFS
    auto sig = makeSine (997.0, 48000.0, 5.0, dbToLinear (-23.0 + 3.0102999566));
    const float* ptr = sig.data();
    engine.process (&ptr, 1, static_cast<int> (sig.size()));

    REQUIRE (engine.getMomentaryLufs() == Approx (-23.0).margin (0.1));
    REQUIRE (engine.getShortTermLufs() == Approx (-23.0).margin (0.1));
    REQUIRE (engine.getIntegratedLufs() == Approx (-23.0).margin (0.1));
}

TEST_CASE ("EBU Tech 3341 Gating: Relative -10 LU gate excludes quiet sections", "[loudness][ebu3341][gating]")
{
    LoudnessEngine engine;
    engine.prepare (48000.0, 2);

    // 10s @ -40 LUFS, 10s @ -23 LUFS, 10s @ -40 LUFS:
    // Stage 1 ungated avg ~ -27.7 LUFS -> relative gate ~ -37.7 LUFS -> -40 LUFS sections are gated out!
    feedStereoConstant (engine, 48000.0, 10.0, 997.0, -40.0);
    feedStereoConstant (engine, 48000.0, 10.0, 997.0, -23.0);
    feedStereoConstant (engine, 48000.0, 10.0, 997.0, -40.0);

    REQUIRE (engine.getIntegratedLufs() == Approx (-23.0).margin (0.15));
}

TEST_CASE ("EBU Tech 3341 Gating: Sections within 10 LU relative gate are included", "[loudness][ebu3341][gating]")
{
    LoudnessEngine engine;
    engine.prepare (48000.0, 2);

    // Equal duration @ -20 LUFS and -28 LUFS (8 LU difference < 10 LU relative gate)
    // Exact mean energy = 0.5 * (10^-2.0 + 10^-2.8) -> 10*log10(...) = -22.371 LUFS
    feedStereoConstant (engine, 48000.0, 10.0, 997.0, -20.0);
    feedStereoConstant (engine, 48000.0, 10.0, 997.0, -28.0);

    const double expected = 10.0 * std::log10 (0.5 * (std::pow (10.0, -2.0) + std::pow (10.0, -2.8)));
    REQUIRE (engine.getIntegratedLufs() == Approx (expected).margin (0.15));
}

TEST_CASE ("EBU Tech 3341 Absolute Gate (-70 LUFS)", "[loudness][ebu3341][gating]")
{
    LoudnessEngine engine;
    engine.prepare (48000.0, 2);

    feedStereoConstant (engine, 48000.0, 5.0, 997.0, -75.0);
    REQUIRE_FALSE (engine.getSnapshot().hasIntegrated);

    feedStereoConstant (engine, 48000.0, 15.0, 997.0, -23.0);
    REQUIRE (engine.getSnapshot().hasIntegrated);
    REQUIRE (engine.getIntegratedLufs() == Approx (-23.0).margin (0.1));
}

TEST_CASE ("EBU Tech 3341 Burst Windows: 400 ms Momentary and 3 s Short-Term", "[loudness][ebu3341][windows]")
{
    LoudnessEngine engine;
    engine.prepare (48000.0, 2);

    // 2s silence + 0.4s burst @ -23 LUFS + 2s silence
    std::vector<float> sil (48000 * 2, 0.0f);
    auto burst400 = makeSine (997.0, 48000.0, 0.4, dbToLinear (-23.0));
    feedStereoVariableBlocks (engine, sil, sil);
    feedStereoVariableBlocks (engine, burst400, burst400);
    feedStereoVariableBlocks (engine, sil, sil);

    REQUIRE (engine.getMaxMomentaryLufs() == Approx (-23.0).margin (0.15));
    // Short-term window is 3.0s, so a 0.4s burst measures -23 + 10*log10(0.4 / 3.0) = -31.75 LUFS
    const double expectedSt = -23.0 + 10.0 * std::log10 (0.4 / 3.0);
    REQUIRE (engine.getMaxShortTermLufs() == Approx (expectedSt).margin (0.15));

    // Reset and test 3.0s burst
    engine.reset();
    auto burst3s = makeSine (997.0, 48000.0, 3.0, dbToLinear (-23.0));
    feedStereoVariableBlocks (engine, sil, sil);
    feedStereoVariableBlocks (engine, burst3s, burst3s);
    feedStereoVariableBlocks (engine, sil, sil);

    REQUIRE (engine.getMaxShortTermLufs() == Approx (-23.0).margin (0.1));
}

TEST_CASE ("EBU Tech 3341 True Peak detects inter-sample peaks accurately", "[loudness][ebu3341][truepeak]")
{
    // fs/4 sine shifted by pi/4 with sample amplitude 1.0 -> actual analog peak is +3.0103 dBTP
    TruePeakMeter tp;
    tp.prepare (48000.0);

    // Smooth fade-in to avoid step transient Gibbs overshoot
    const int total = 400;
    for (int i = 0; i < total; ++i)
    {
        const double env = (i < 64) ? (0.5 - 0.5 * std::cos (std::numbers::pi * static_cast<double> (i) / 64.0)) : 1.0;
        const float sample = static_cast<float> (env * std::sqrt (2.0) * std::sin (2.0 * std::numbers::pi * 0.25 * static_cast<double> (i) + std::numbers::pi * 0.25));
        tp.processSample (0, sample);
    }

    REQUIRE (tp.getChannelSamplePeakDbFS (0) == Approx (0.0).margin (0.01));
    REQUIRE (tp.getChannelTruePeakDbTP (0) == Approx (3.0103).margin (0.05));
    REQUIRE (tp.getMaxTruePeakDbTP() >= tp.getMaxSamplePeakDbFS());

    // 1 kHz sine at -6 dBFS peak -> True Peak = -6.0 dBTP, Sample Peak = -6.0 dBFS
    tp.reset();
    auto s1k = makeSine (1000.0, 48000.0, 0.2, dbToLinear (-6.0));
    for (float v : s1k)
        tp.processSample (0, v);
    REQUIRE (tp.getChannelTruePeakDbTP (0) == Approx (-6.0).margin (0.02));
    REQUIRE (tp.getChannelSamplePeakDbFS (0) == Approx (-6.0).margin (0.02));
}

TEST_CASE ("EBU Tech 3342 Loudness Range (LRA) test signals", "[loudness][ebu3342][lra]")
{
    SECTION ("Steady signal has LRA = 0 LU")
    {
        LoudnessEngine engine;
        engine.prepare (48000.0, 2);
        feedStereoConstant (engine, 48000.0, 12.0, 997.0, -23.0);
        REQUIRE (engine.getLoudnessRangeLu() == Approx (0.0).margin (0.1));
    }

    SECTION ("10 LU dynamic contrast (EBU 3342 case 1)")
    {
        LoudnessEngine engine;
        engine.prepare (48000.0, 2);
        feedStereoConstant (engine, 48000.0, 20.0, 997.0, -20.0);
        feedStereoConstant (engine, 48000.0, 20.0, 997.0, -30.0);
        REQUIRE (engine.getLoudnessRangeLu() == Approx (10.0).margin (0.2));
    }

    SECTION ("5 LU dynamic contrast (EBU 3342 case 2)")
    {
        LoudnessEngine engine;
        engine.prepare (48000.0, 2);
        feedStereoConstant (engine, 48000.0, 20.0, 997.0, -20.0);
        feedStereoConstant (engine, 48000.0, 20.0, 997.0, -25.0);
        REQUIRE (engine.getLoudnessRangeLu() == Approx (5.0).margin (0.2));
    }

    SECTION ("LRA relative -20 LU gate excludes very quiet section")
    {
        LoudnessEngine engine;
        engine.prepare (48000.0, 2);
        feedStereoConstant (engine, 48000.0, 20.0, 997.0, -15.0);
        feedStereoConstant (engine, 48000.0, 20.0, 997.0, -25.0);
        feedStereoConstant (engine, 48000.0, 20.0, 997.0, -50.0); // > 20 LU below avg, gated out
        REQUIRE (engine.getLoudnessRangeLu() == Approx (10.0).margin (0.3));
    }
}

TEST_CASE ("PLR and PSR dynamics readouts match TruePeak - Loudness", "[loudness][dynamics]")
{
    LoudnessEngine engine;
    engine.prepare (48000.0, 1);

    // Mono 997 Hz sine at -6 dBFS peak -> True Peak = -6.0 dBTP, Loudness = -9.01 LUFS -> PLR = PSR = 3.01 dB
    auto sig = makeSine (997.0, 48000.0, 5.0, dbToLinear (-6.0));
    const float* ptr = sig.data();
    engine.process (&ptr, 1, static_cast<int> (sig.size()));

    REQUIRE (engine.getPlrDb() == Approx (3.01).margin (0.15));
    REQUIRE (engine.getPsrDb() == Approx (3.01).margin (0.15));
}
