#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "plugin/PluginProcessor.h"
#include "dsp/SpectrumAnalyzer.h"

#include <chrono>
#include <cmath>
#include <cstring>
#include <numbers>
#include <random>
#include <vector>

using Catch::Approx;

namespace
{
// Voss-McCartney / Paul Kellet pink noise filter (-3 dB/oct)
std::vector<float> makePinkNoise (int numSamples, uint32_t seed = 42)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<double> dist (-1.0, 1.0);
    std::vector<float> out (static_cast<size_t> (numSamples));

    double b0 = 0.0, b1 = 0.0, b2 = 0.0, b3 = 0.0, b4 = 0.0, b5 = 0.0, b6 = 0.0;
    for (int i = 0; i < numSamples; ++i)
    {
        const double white = dist (rng);
        b0 = 0.99886 * b0 + white * 0.0555179;
        b1 = 0.99332 * b1 + white * 0.0750759;
        b2 = 0.96900 * b2 + white * 0.1538520;
        b3 = 0.86650 * b3 + white * 0.3104856;
        b4 = 0.55000 * b4 + white * 0.5329522;
        b5 = -0.7616 * b5 - white * 0.0168980;
        const double pink = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362) * 0.08;
        b6 = white * 0.115926;
        out[static_cast<size_t> (i)] = static_cast<float> (pink);
    }
    return out;
}
} // namespace

TEST_CASE ("Pink noise spectrum is flat with +3 dB/oct slope tilt", "[spectrum][pink]")
{
    constexpr double fs = 48000.0;
    auto pink = makePinkNoise (48000 * 4);

    rare::dsp::SpectrumConfig cfg;
    cfg.fftOrder = 12;
    cfg.smoothing = rare::dsp::SpectrumSmoothing::ThirdOctave;
    cfg.slopeTiltDbPerOct = 3.0;
    cfg.channelMode = rare::dsp::SpectrumChannelMode::Stereo;

    std::array<float, rare::dsp::SpectrumAnalyzer::kNumDisplayBins> spec {};
    rare::dsp::SpectrumAnalyzer::computeStaticSpectrum (pink.data(), pink.data(),
                                                        static_cast<int> (pink.size()), fs, cfg, spec);

    const float db125 = spec[static_cast<size_t> (rare::dsp::SpectrumAnalyzer::frequencyToBinIndex (125.0))];
    const float db1k  = spec[static_cast<size_t> (rare::dsp::SpectrumAnalyzer::frequencyToBinIndex (1000.0))];
    const float db8k  = spec[static_cast<size_t> (rare::dsp::SpectrumAnalyzer::frequencyToBinIndex (8000.0))];

    REQUIRE (std::abs (db125 - db1k) < 3.0f);
    REQUIRE (std::abs (db8k - db1k) < 3.0f);
}

TEST_CASE ("Full RareMeterAudioProcessor state save and restore preserves all user settings", "[state]")
{
    RareMeterAudioProcessor src;
    src.prepareToPlay (48000.0, 256);

    src.setTheme (rare::ui::ThemeId::EightBit, false);
    src.setEightBitPalette (rare::ui::EightBitPalette::GameBoy);
    src.setRetroSfxEnabled (false);
    src.setLayoutPreset (rare::ui::LayoutPreset::Spectrum);
    src.setPlatformIndex (src.getPlatformModel().findIndexById ("spotify_loud"));
    src.setAutoResetOnSongStart (false);
    src.setLevelMatchEnabled (false);
    src.setLevelMatchMode (rare::dsp::LevelMatchMode::ShortTermLive);
    src.setListenReference (true);
    src.getReferencePlayer().setActiveSlot (2);
    src.getReferencePlayer().setOffsetSeconds (2, 3.75);
    src.getReferencePlayer().setMixDropMarker (2, 16.0);
    src.getReferencePlayer().setRefDropMarker (2, 19.75);

    rare::dsp::SpectrumConfig cfg;
    cfg.fftOrder = 13;
    cfg.smoothing = rare::dsp::SpectrumSmoothing::SixthOctave;
    cfg.slopeTiltDbPerOct = 4.5;
    cfg.channelMode = rare::dsp::SpectrumChannelMode::Side;
    cfg.averageMode = true;
    src.setSpectrumConfig (cfg);

    juce::MemoryBlock stateBlob;
    src.getStateInformation (stateBlob);
    REQUIRE (stateBlob.getSize() > 0);

    RareMeterAudioProcessor dst;
    dst.prepareToPlay (48000.0, 256);
    dst.setStateInformation (stateBlob.getData(), static_cast<int> (stateBlob.getSize()));

    REQUIRE (dst.getTheme() == rare::ui::ThemeId::EightBit);
    REQUIRE (dst.getEightBitPalette() == rare::ui::EightBitPalette::GameBoy);
    REQUIRE_FALSE (dst.getCrtGlowEnabled());
    REQUIRE_FALSE (dst.getRetroSfxEnabled());
    REQUIRE (dst.getLayoutPreset() == rare::ui::LayoutPreset::Spectrum);
    REQUIRE (dst.getPlatformIndex() == src.getPlatformIndex());
    REQUIRE_FALSE (dst.getAutoResetOnSongStart());
    REQUIRE_FALSE (dst.getLevelMatchEnabled());
    REQUIRE (dst.getLevelMatchMode() == rare::dsp::LevelMatchMode::ShortTermLive);
    REQUIRE (dst.getListenReference());
    REQUIRE (dst.getReferencePlayer().getActiveSlot() == 2);
    REQUIRE (dst.getReferencePlayer().getOffsetSeconds (2) == Approx (3.75).margin (1e-5));
    REQUIRE (dst.getReferencePlayer().getMixDropMarker (2) == Approx (16.0).margin (1e-5));
    REQUIRE (dst.getReferencePlayer().getRefDropMarker (2) == Approx (19.75).margin (1e-5));
    REQUIRE (dst.getSpectrumConfig().fftOrder == 13);
    REQUIRE (dst.getSpectrumConfig().smoothing == rare::dsp::SpectrumSmoothing::SixthOctave);
    REQUIRE (dst.getSpectrumConfig().slopeTiltDbPerOct == Approx (4.5).margin (1e-5));
    REQUIRE (dst.getSpectrumConfig().channelMode == rare::dsp::SpectrumChannelMode::Side);
    REQUIRE (dst.getSpectrumConfig().averageMode);
}

TEST_CASE ("Platform Preview applies gain when active and returns to bit-identical pass-through when Off", "[preview]")
{
    RareMeterAudioProcessor proc;
    proc.prepareToPlay (48000.0, 256);

    // Feed 5 seconds of -10.0 LUFS stereo sine so Integrated LUFS settles to -10.0 LUFS
    const double amp = std::pow (10.0, -10.0 / 20.0);
    juce::AudioBuffer<float> buf (2, 256);
    juce::MidiBuffer midi;
    double phase = 0.0;
    const double dPhase = 2.0 * std::numbers::pi * 997.0 / 48000.0;

    for (int block = 0; block < (48000 * 5) / 256; ++block)
    {
        for (int i = 0; i < 256; ++i)
        {
            const float v = static_cast<float> (amp * std::sin (phase));
            buf.setSample (0, i, v);
            buf.setSample (1, i, v);
            phase += dPhase;
        }
        proc.processBlock (buf, midi);
    }

    REQUIRE (proc.getLatestLoudnessSnapshot().integratedLufs == Approx (-10.0).margin (0.15));

    // Turn on Spotify Normal (-14.0 LUFS -> -4.0 dB gain)
    proc.setPlatformIndex (proc.getPlatformModel().findIndexById ("spotify_normal"));
    float outPeak = 0.0f;
    for (int block = 0; block < 40; ++block)
    {
        for (int i = 0; i < 256; ++i)
        {
            const float v = static_cast<float> (amp * std::sin (phase));
            buf.setSample (0, i, v);
            buf.setSample (1, i, v);
            phase += dPhase;
        }
        proc.processBlock (buf, midi);
        if (block == 39)
            outPeak = buf.getMagnitude (0, 256);
    }

    const double expectedAmp = std::pow (10.0, -14.0 / 20.0);
    REQUIRE (static_cast<double> (outPeak) == Approx (expectedAmp).margin (0.02));
    // Crucial: metering must STILL reflect the pre-preview dry mix (-10.0 LUFS), no feedback loop!
    REQUIRE (proc.getLatestLoudnessSnapshot().integratedLufs == Approx (-10.0).margin (0.2));

    // Turn Preview back OFF -> settles back to bit-identical pass-through
    proc.setPlatformIndex (-1);
    for (int block = 0; block < 40; ++block)
    {
        for (int i = 0; i < 256; ++i)
        {
            const float v = static_cast<float> (amp * std::sin (phase));
            buf.setSample (0, i, v);
            buf.setSample (1, i, v);
            phase += dPhase;
        }
        proc.processBlock (buf, midi);
    }

    std::vector<float> dryL (256), dryR (256);
    for (int i = 0; i < 256; ++i)
    {
        const float v = static_cast<float> (amp * std::sin (phase));
        dryL[static_cast<size_t> (i)] = v;
        dryR[static_cast<size_t> (i)] = v;
        buf.setSample (0, i, v);
        buf.setSample (1, i, v);
        phase += dPhase;
    }
    proc.processBlock (buf, midi);
    REQUIRE (std::memcmp (buf.getReadPointer (0), dryL.data(), 256 * sizeof (float)) == 0);
    REQUIRE (std::memcmp (buf.getReadPointer (1), dryR.data(), 256 * sizeof (float)) == 0);
}

TEST_CASE ("Audio-thread CPU load stays well below 2% of one core at 48 kHz / 256 samples", "[performance]")
{
    RareMeterAudioProcessor proc;
    proc.prepareToPlay (48000.0, 256);

    constexpr int blockSize = 256;
    constexpr int numBlocks = 1875; // 10.0 seconds of audio at 48 kHz
    juce::AudioBuffer<float> buf (2, blockSize);
    juce::MidiBuffer midi;

    for (int i = 0; i < blockSize; ++i)
    {
        const float v = 0.25f * std::sin (2.0f * std::numbers::pi_v<float> * 440.0f * static_cast<float> (i) / 48000.0f);
        buf.setSample (0, i, v);
        buf.setSample (1, i, v * 0.8f);
    }

    // Warmup
    for (int b = 0; b < 50; ++b)
        proc.processBlock (buf, midi);

    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < numBlocks; ++b)
        proc.processBlock (buf, midi);
    const auto t1 = std::chrono::steady_clock::now();

    const double elapsedMs = std::chrono::duration<double, std::milli> (t1 - t0).count();
    const double audioMs = (static_cast<double> (numBlocks * blockSize) / 48000.0) * 1000.0;
    const double cpuPercent = (elapsedMs / audioMs) * 100.0;

    INFO ("Measured DSP CPU at 48 kHz / 256 samples: " << cpuPercent << "% (" << elapsedMs << " ms for " << audioMs << " ms audio)");
    // SPEC section 9: under 2% of one core at 48 kHz / 256 samples with UI closed
    REQUIRE (cpuPercent < 2.0);
}

TEST_CASE ("RetroSfxSynth is bit-identical when idle and synthesizes crisp pulse blips when triggered", "[sfx]")
{
    rare::dsp::RetroSfxSynth synth;
    synth.prepare (48000.0);

    std::vector<float> bufL (256, 0.25f);
    std::vector<float> bufR (256, -0.25f);
    float* ptrs[2] = { bufL.data(), bufR.data() };

    // Idle: must not modify audio at all
    REQUIRE_FALSE (synth.processAdd (ptrs, 2, 256, true));
    REQUIRE (bufL[0] == Approx (0.25f).margin (1e-7f));

    // Trigger 8-bit theme power-up chime
    synth.trigger (rare::dsp::RetroSfxId::Theme8Bit);
    std::vector<float> zeroL (256, 0.0f);
    std::vector<float> zeroR (256, 0.0f);
    float* zPtrs[2] = { zeroL.data(), zeroR.data() };
    REQUIRE (synth.processAdd (zPtrs, 2, 256, true));

    float peak = 0.0f;
    for (float v : zeroL)
        peak = std::max (peak, std::abs (v));
    REQUIRE (peak > 0.05f);
    REQUIRE (peak < 0.20f);

    // After ~300 ms, synth automatically finishes and returns to bit-identical idle
    for (int b = 0; b < 60; ++b)
    {
        std::fill (zeroL.begin(), zeroL.end(), 0.0f);
        std::fill (zeroR.begin(), zeroR.end(), 0.0f);
        synth.processAdd (zPtrs, 2, 256, true);
    }
    REQUIRE_FALSE (synth.isActive());
    REQUIRE_FALSE (synth.processAdd (zPtrs, 2, 256, true));
}
