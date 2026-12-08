#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "dsp/PlatformModel.h"
#include "dsp/ReferencePlayer.h"
#include "dsp/ComparisonEngine.h"

#include <cmath>
#include <numbers>

using Catch::Approx;
using namespace rare::dsp;

namespace
{
juce::AudioBuffer<float> makeStereoSineBuffer (double freqHz, double fs, double sec, double peakDb)
{
    const int n = static_cast<int> (std::llround (fs * sec));
    juce::AudioBuffer<float> buf (2, n);
    const double amp = std::pow (10.0, peakDb / 20.0);
    const double w = 2.0 * std::numbers::pi * freqHz / fs;
    for (int i = 0; i < n; ++i)
    {
        const float v = static_cast<float> (amp * std::sin (w * static_cast<double> (i)));
        buf.setSample (0, i, v);
        buf.setSample (1, i, v);
    }
    return buf;
}
} // namespace

TEST_CASE ("PlatformModel loads platforms.json and applies platform normalization rules", "[platforms]")
{
    PlatformModel model;
    REQUIRE (model.getPlatforms().size() >= 6);

    const int spotifyNormal = model.findIndexById ("spotify_normal");
    const int spotifyLoud   = model.findIndexById ("spotify_loud");
    const int appleMusic    = model.findIndexById ("apple_music");
    const int youtube       = model.findIndexById ("youtube");
    const int soundcloud    = model.findIndexById ("soundcloud");

    REQUIRE (spotifyNormal >= 0);
    REQUIRE (spotifyLoud >= 0);
    REQUIRE (appleMusic >= 0);
    REQUIRE (youtube >= 0);
    REQUIRE (soundcloud >= 0);

    // Hot master at -10.8 LUFS, -0.5 dBTP
    const auto spHot = model.evaluate (spotifyNormal, -10.8, true, -0.5);
    REQUIRE (spHot.appliedGainDb == Approx (-3.2).margin (0.05));
    REQUIRE (spHot.summaryText.find ("down 3.2 dB") != std::string::npos);

    // Quiet track at -18.0 LUFS, -4.0 dBTP:
    // YouTube is down-only -> 0.0 dB
    const auto ytQuiet = model.evaluate (youtube, -18.0, true, -4.0);
    REQUIRE (ytQuiet.appliedGainDb == Approx (0.0).margin (0.01));

    // Spotify Normal turns quiet track UP by +4.0 dB, engaging limiter at -1.0 dBTP
    const auto spQuiet = model.evaluate (spotifyNormal, -18.0, true, -4.0);
    REQUIRE (spQuiet.appliedGainDb == Approx (4.0).margin (0.05));
    REQUIRE (spQuiet.limiterEngaged);

    // Apple Music (-16 LUFS) turns -18 LUFS up by +2.0 dB (predicted TP -2.0 <= -1.0 ceiling)
    const auto amQuiet = model.evaluate (appleMusic, -18.0, true, -4.0);
    REQUIRE (amQuiet.appliedGainDb == Approx (2.0).margin (0.05));

    // Apple Music clamps positive gain when peak headroom would exceed -1.0 dBTP
    const auto amClamped = model.evaluate (appleMusic, -20.0, true, -2.0);
    REQUIRE (amClamped.appliedGainDb == Approx (1.0).margin (0.05));

    // SoundCloud does not normalize
    const auto sc = model.evaluate (soundcloud, -8.0, true, -0.2);
    REQUIRE (sc.appliedGainDb == Approx (0.0).margin (0.01));
    REQUIRE (sc.headroomWarning);
}

TEST_CASE ("ReferencePlayer offline analysis, playhead sync, Align Drop, and click-free A/B crossfade", "[reference]")
{
    constexpr double fs = 48000.0;
    ReferencePlayer player;
    player.prepare (fs);

    // Create 4-second reference at -14.0 LUFS
    auto refBuf = makeStereoSineBuffer (997.0, fs, 4.0, -14.0);
    REQUIRE (player.loadFromBufferSync (0, refBuf, fs, "RefTrack"));

    auto data = player.getActiveData();
    REQUIRE (data != nullptr);
    REQUIRE (data->hasIntegrated);
    REQUIRE (data->integratedLufs == Approx (-14.0).margin (0.15));
    REQUIRE (! data->waveform.empty());
    REQUIRE (! data->frames.empty());

    // Align Drop test: mix drop at 10.0s, ref drop at 12.5s -> offset = +2.5s
    player.setMixDropMarker (0, 10.0);
    player.setRefDropMarker (0, 12.5);
    player.alignDrops (0);
    REQUIRE (player.getOffsetSeconds (0) == Approx (2.5).margin (1e-6));
    player.setOffsetSeconds (0, 0.0);

    // Level match test: mix at -18.0 LUFS vs ref at -14.0 LUFS -> gain = -4.0 dB
    const double matchDb = player.computeLevelMatchGainDb (-18.0, true, -18.0, LevelMatchMode::Integrated, true);
    REQUIRE (matchDb == Approx (-4.0).margin (0.15));

    // Bit-identical pass-through when listenReference = false
    juce::AudioBuffer<float> mixBuf (2, 256);
    mixBuf.clear();
    for (int i = 0; i < 256; ++i)
    {
        mixBuf.setSample (0, i, 0.25f);
        mixBuf.setSample (1, i, -0.25f);
    }
    REQUIRE_FALSE (player.processAudio (mixBuf, 1.0, true, false, 1.0));
    REQUIRE (mixBuf.getSample (0, 0) == Approx (0.25f).margin (1e-7f));

    // When transport is stopped and listenReference = true, reference outputs silence after crossfade
    juce::AudioBuffer<float> stoppedBuf (2, 2048);
    for (int i = 0; i < 2048; ++i)
    {
        stoppedBuf.setSample (0, i, 0.5f);
        stoppedBuf.setSample (1, i, 0.5f);
    }
    REQUIRE (player.processAudio (stoppedBuf, 1.0, false, true, 1.0));
    REQUIRE (std::abs (stoppedBuf.getSample (0, 2047)) < 1e-5f);

    // When transport is playing at 1.0s, reference audio plays cleanly
    juce::AudioBuffer<float> playBuf (2, 2048);
    playBuf.clear();
    REQUIRE (player.processAudio (playBuf, 1.0, true, true, 1.0));
    float maxAbs = 0.0f;
    for (int i = 0; i < 2048; ++i)
        maxAbs = std::max (maxAbs, std::abs (playBuf.getSample (0, i)));
    REQUIRE (maxAbs == Approx (std::pow (10.0, -14.0 / 20.0)).margin (0.02));
}

TEST_CASE ("ComparisonEngine produces smoothed difference curve and plain-English insights", "[comparison]")
{
    std::array<float, SpectrumAnalyzer::kNumDisplayBins> mixSpec {};
    std::array<float, SpectrumAnalyzer::kNumDisplayBins> refSpec {};
    mixSpec.fill (-30.0f);
    refSpec.fill (-30.0f);

    // Make mix 4 dB lighter in Bass (60-120 Hz) and 3 dB louder in Presence (2-6 kHz)
    for (int i = 0; i < SpectrumAnalyzer::kNumDisplayBins; ++i)
    {
        const float f = SpectrumAnalyzer::binIndexToFrequency (i);
        if (f >= 60.0f && f <= 120.0f)
            mixSpec[static_cast<size_t> (i)] = -34.0f;
        if (f >= 2000.0f && f <= 6000.0f)
            mixSpec[static_cast<size_t> (i)] = -27.0f;
    }

    const auto res = ComparisonEngine::compare (mixSpec, refSpec, 0.0, 0.0,
                                                { 0.1, 0.2, 0.3, 0.4 },
                                                { 0.1, 0.3, 0.3, 0.5 },
                                                -14.0, -11.0);
    REQUIRE (res.valid);
    REQUIRE (res.loudnessDeltaLu == Approx (-3.0).margin (0.01));
    REQUIRE (res.insights.size() >= 2);
    REQUIRE (res.insights[0].message.find ("lighter at 60-120 Hz") != std::string::npos);
}
