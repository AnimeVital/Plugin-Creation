#pragma once

#include "SpectrumAnalyzer.h"
#include "StereoAnalyzer.h"
#include <array>
#include <string>
#include <vector>

namespace rare::dsp
{

struct BandDifferenceInsight
{
    std::string bandName;
    double lowHz = 20.0;
    double highHz = 20000.0;
    double deltaDb = 0.0; // mix - reference (positive = mix is louder in this band)
    std::string message;  // e.g. "Mix is 2.5 dB lighter at 60-120 Hz"
};

struct ComparisonResult
{
    bool valid = false;
    std::array<float, SpectrumAnalyzer::kNumDisplayBins> mixSpectrumDb {};
    std::array<float, SpectrumAnalyzer::kNumDisplayBins> refSpectrumDb {};
    std::array<float, SpectrumAnalyzer::kNumDisplayBins> differenceDb {}; // mix - ref (smoothed)

    std::array<double, 4> mixBandWidth { 0.0, 0.0, 0.0, 0.0 };
    std::array<double, 4> refBandWidth { 0.0, 0.0, 0.0, 0.0 };
    std::array<double, 4> bandWidthDelta { 0.0, 0.0, 0.0, 0.0 };

    double loudnessDeltaLu = 0.0; // mix - ref
    std::vector<BandDifferenceInsight> insights;
};

/**
 * Computes playhead-synced side-by-side comparison between Mix and Reference:
 * - Smoothed spectral difference curve (mix minus reference)
 * - Plain-English tonal diagnostics per musical band
 * - Per-band stereo width delta & instantaneous loudness delta
 */
class ComparisonEngine
{
public:
    static ComparisonResult compare (const std::array<float, SpectrumAnalyzer::kNumDisplayBins>& mixSpecDb,
                                     const std::array<float, SpectrumAnalyzer::kNumDisplayBins>& refSpecZeroTiltDb,
                                     double activeSlopeTiltDbPerOct,
                                     double levelMatchGainDb,
                                     const std::array<double, 4>& mixBandWidth,
                                     const std::array<double, 4>& refBandWidth,
                                     double mixLufs,
                                     double refLufs);
};

} // namespace rare::dsp
