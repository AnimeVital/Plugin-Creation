#include "ComparisonEngine.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace rare::dsp
{

namespace
{
struct BandDef
{
    const char* name;
    const char* rangeLabel;
    double lowHz;
    double highHz;
};

constexpr std::array<BandDef, 6> kInsightBands { {
    { "Sub",      "20-60 Hz",    20.0,    60.0 },
    { "Bass",     "60-120 Hz",   60.0,   120.0 },
    { "Low-Mid",  "120-400 Hz", 120.0,   400.0 },
    { "Mid",      "400-2k Hz",  400.0,  2000.0 },
    { "Presence", "2-6 kHz",   2000.0,  6000.0 },
    { "Air",      "6-16 kHz",  6000.0, 16000.0 }
} };

std::string formatDb1 (double v)
{
    std::ostringstream oss;
    oss << std::fixed << std::setprecision (1) << v;
    return oss.str();
}
} // namespace

ComparisonResult ComparisonEngine::compare (const std::array<float, SpectrumAnalyzer::kNumDisplayBins>& mixSpecDb,
                                            const std::array<float, SpectrumAnalyzer::kNumDisplayBins>& refSpecZeroTiltDb,
                                            double activeSlopeTiltDbPerOct,
                                            double levelMatchGainDb,
                                            const std::array<double, 4>& mixBandWidth,
                                            const std::array<double, 4>& refBandWidth,
                                            double mixLufs,
                                            double refLufs)
{
    ComparisonResult res;
    res.valid = true;
    res.mixSpectrumDb = mixSpecDb;
    res.mixBandWidth = mixBandWidth;
    res.refBandWidth = refBandWidth;

    for (size_t b = 0; b < 4; ++b)
        res.bandWidthDelta[b] = mixBandWidth[b] - refBandWidth[b];

    res.loudnessDeltaLu = (mixLufs > -100.0 && refLufs > -100.0) ? (mixLufs - refLufs) : 0.0;

    // Apply current slope tilt + level match gain to reference spectrum so curves align apples-to-apples
    std::array<float, SpectrumAnalyzer::kNumDisplayBins> rawDiff {};
    for (int i = 0; i < SpectrumAnalyzer::kNumDisplayBins; ++i)
    {
        const double f = static_cast<double> (SpectrumAnalyzer::binIndexToFrequency (i));
        const double tilt = activeSlopeTiltDbPerOct * std::log2 (f / 1000.0);
        const float refAdjusted = std::clamp (
            static_cast<float> (static_cast<double> (refSpecZeroTiltDb[static_cast<size_t> (i)]) + tilt + levelMatchGainDb),
            -120.0f, 12.0f);

        res.refSpectrumDb[static_cast<size_t> (i)] = refAdjusted;

        // Only compute difference where at least one signal is above noise floor
        if (mixSpecDb[static_cast<size_t> (i)] > -95.0f && refAdjusted > -95.0f)
            rawDiff[static_cast<size_t> (i)] = std::clamp (mixSpecDb[static_cast<size_t> (i)] - refAdjusted, -24.0f, 24.0f);
        else
            rawDiff[static_cast<size_t> (i)] = 0.0f;
    }

    // Smooth the difference curve with a 9-bin moving average (~1/3 octave) for clean visual readability
    constexpr int halfWin = 4;
    for (int i = 0; i < SpectrumAnalyzer::kNumDisplayBins; ++i)
    {
        float sum = 0.0f;
        int cnt = 0;
        for (int k = i - halfWin; k <= i + halfWin; ++k)
        {
            if (k >= 0 && k < SpectrumAnalyzer::kNumDisplayBins)
            {
                sum += rawDiff[static_cast<size_t> (k)];
                ++cnt;
            }
        }
        res.differenceDb[static_cast<size_t> (i)] = (cnt > 0) ? (sum / static_cast<float> (cnt)) : 0.0f;
    }

    // Generate plain-English tonal insights for bands differing by >= 1.5 dB
    for (const auto& bd : kInsightBands)
    {
        const int b0 = SpectrumAnalyzer::frequencyToBinIndex (bd.lowHz);
        const int b1 = SpectrumAnalyzer::frequencyToBinIndex (bd.highHz);
        double sum = 0.0;
        int validBins = 0;
        for (int i = b0; i <= b1; ++i)
        {
            if (mixSpecDb[static_cast<size_t> (i)] > -90.0f && res.refSpectrumDb[static_cast<size_t> (i)] > -90.0f)
            {
                sum += static_cast<double> (res.differenceDb[static_cast<size_t> (i)]);
                ++validBins;
            }
        }

        if (validBins == 0)
            continue;

        const double avgDelta = sum / static_cast<double> (validBins);
        if (std::abs (avgDelta) >= 1.5)
        {
            BandDifferenceInsight ins;
            ins.bandName = bd.name;
            ins.lowHz = bd.lowHz;
            ins.highHz = bd.highHz;
            ins.deltaDb = avgDelta;
            if (avgDelta > 0.0)
                ins.message = "Mix has " + formatDb1 (avgDelta) + " dB more at " + bd.rangeLabel;
            else
                ins.message = "Mix is " + formatDb1 (-avgDelta) + " dB lighter at " + bd.rangeLabel;
            res.insights.push_back (std::move (ins));
        }
    }

    // Sort most prominent differences first
    std::sort (res.insights.begin(), res.insights.end(),
               [] (const BandDifferenceInsight& a, const BandDifferenceInsight& b)
               {
                   return std::abs (a.deltaDb) > std::abs (b.deltaDb);
               });

    return res;
}

} // namespace rare::dsp
