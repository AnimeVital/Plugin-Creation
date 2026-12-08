#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "dsp/StereoAnalyzer.h"
#include "dsp/SpectrumAnalyzer.h"

#include <cmath>
#include <numbers>
#include <vector>

using Catch::Approx;
using namespace rare::dsp;

namespace
{
std::vector<float> makeSine (double freqHz, double fs, double sec, double amp, double phase = 0.0)
{
    const size_t n = static_cast<size_t> (std::llround (fs * sec));
    std::vector<float> out (n);
    const double w = 2.0 * std::numbers::pi * freqHz / fs;
    for (size_t i = 0; i < n; ++i)
        out[i] = static_cast<float> (amp * std::sin (w * static_cast<double> (i) + phase));
    return out;
}
} // namespace

TEST_CASE ("StereoAnalyzer measures correlation, balance, and low-end mono warning accurately", "[stereo]")
{
    constexpr double fs = 48000.0;

    SECTION ("Mono signal: correlation = +1.0, width = 0, balance = 0, no mono warning")
    {
        StereoAnalyzer sa;
        sa.prepare (fs);
        auto s = makeSine (80.0, fs, 2.0, 0.5);
        const float* ptrs[2] = { s.data(), s.data() };
        sa.process (ptrs, 2, static_cast<int> (s.size()));

        const auto snap = sa.getSnapshot();
        REQUIRE (snap.signalActive);
        REQUIRE (snap.correlation == Approx (1.0).margin (0.01));
        REQUIRE (snap.balance == Approx (0.0).margin (0.01));
        REQUIRE (snap.overallWidth == Approx (0.0).margin (0.01));
        REQUIRE_FALSE (snap.lowEndMonoWarning);
    }

    SECTION ("Polarity-inverted stereo: correlation = -1.0, width = 1.0, triggers low-end mono warning")
    {
        StereoAnalyzer sa;
        sa.prepare (fs);
        auto l = makeSine (65.0, fs, 2.0, 0.5);
        std::vector<float> r (l.size());
        for (size_t i = 0; i < l.size(); ++i)
            r[i] = -l[i];

        const float* ptrs[2] = { l.data(), r.data() };
        sa.process (ptrs, 2, static_cast<int> (l.size()));

        const auto snap = sa.getSnapshot();
        REQUIRE (snap.correlation == Approx (-1.0).margin (0.02));
        REQUIRE (snap.overallWidth == Approx (1.0).margin (0.02));
        REQUIRE (snap.bandCorrelation[0] == Approx (-1.0).margin (0.05));
        REQUIRE (snap.lowEndMonoWarning);
    }

    SECTION ("Hard-panned right signal: balance = +1.0")
    {
        StereoAnalyzer sa;
        sa.prepare (fs);
        auto r = makeSine (1000.0, fs, 2.0, 0.5);
        std::vector<float> l (r.size(), 0.0f);
        const float* ptrs[2] = { l.data(), r.data() };
        sa.process (ptrs, 2, static_cast<int> (l.size()));

        const auto snap = sa.getSnapshot();
        REQUIRE (snap.balance == Approx (1.0).margin (0.01));
    }

    SECTION ("High-frequency stereo width does NOT trigger low-end mono warning")
    {
        StereoAnalyzer sa;
        sa.prepare (fs);
        auto low = makeSine (70.0, fs, 2.0, 0.4);
        auto hiL = makeSine (5000.0, fs, 2.0, 0.3);
        std::vector<float> l (low.size()), r (low.size());
        for (size_t i = 0; i < low.size(); ++i)
        {
            l[i] = low[i] + hiL[i];
            r[i] = low[i] - hiL[i]; // High band out-of-phase, low band strictly mono
        }

        const float* ptrs[2] = { l.data(), r.data() };
        sa.process (ptrs, 2, static_cast<int> (l.size()));

        const auto snap = sa.getSnapshot();
        REQUIRE_FALSE (snap.lowEndMonoWarning);
        REQUIRE (snap.bandWidth[0] < 0.05);
        REQUIRE (snap.bandWidth[3] > 0.90);
    }
}

TEST_CASE ("SpectrumAnalyzer locates sine peaks, respects M/S modes and slope tilt", "[spectrum]")
{
    constexpr double fs = 48000.0;
    auto sine1k = makeSine (1000.0, fs, 0.5, 1.0);

    SpectrumConfig cfg;
    cfg.fftOrder = 12;
    cfg.smoothing = SpectrumSmoothing::None;
    cfg.slopeTiltDbPerOct = 0.0;
    cfg.channelMode = SpectrumChannelMode::Stereo;

    std::array<float, SpectrumAnalyzer::kNumDisplayBins> spec {};
    SpectrumAnalyzer::computeStaticSpectrum (sine1k.data(), sine1k.data(),
                                             static_cast<int> (sine1k.size()), fs, cfg, spec);

    const int bin1k = SpectrumAnalyzer::frequencyToBinIndex (1000.0);
    const int bin100 = SpectrumAnalyzer::frequencyToBinIndex (100.0);

    REQUIRE (spec[static_cast<size_t> (bin1k)] > -3.0f);
    REQUIRE (spec[static_cast<size_t> (bin1k)] < 1.5f);
    REQUIRE (spec[static_cast<size_t> (bin100)] < -50.0f);

    // Side channel of mono signal should be silent
    cfg.channelMode = SpectrumChannelMode::Side;
    SpectrumAnalyzer::computeStaticSpectrum (sine1k.data(), sine1k.data(),
                                             static_cast<int> (sine1k.size()), fs, cfg, spec);
    REQUIRE (spec[static_cast<size_t> (bin1k)] < -90.0f);

    // Slope tilt +3 dB/oct anchored at 1 kHz boosts 4 kHz (+2 oct) by +6 dB relative to 0 dB/oct
    auto sine4k = makeSine (4000.0, fs, 0.5, 0.5);
    cfg.channelMode = SpectrumChannelMode::Stereo;
    cfg.slopeTiltDbPerOct = 0.0;
    std::array<float, SpectrumAnalyzer::kNumDisplayBins> flat4k {};
    SpectrumAnalyzer::computeStaticSpectrum (sine4k.data(), sine4k.data(),
                                             static_cast<int> (sine4k.size()), fs, cfg, flat4k);

    cfg.slopeTiltDbPerOct = 3.0;
    std::array<float, SpectrumAnalyzer::kNumDisplayBins> tilt4k {};
    SpectrumAnalyzer::computeStaticSpectrum (sine4k.data(), sine4k.data(),
                                             static_cast<int> (sine4k.size()), fs, cfg, tilt4k);

    const int bin4k = SpectrumAnalyzer::frequencyToBinIndex (4000.0);
    REQUIRE ((tilt4k[static_cast<size_t> (bin4k)] - flat4k[static_cast<size_t> (bin4k)]) == Approx (6.0).margin (0.2));
}
