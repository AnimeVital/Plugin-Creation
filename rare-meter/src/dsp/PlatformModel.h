#pragma once

#include <juce_core/juce_core.h>
#include <string>
#include <vector>

namespace rare::dsp
{

struct PlatformSpec
{
    std::string id;
    std::string name;
    std::string mode;
    std::string group;
    bool normalizes = true;
    double targetLufs = -14.0;
    bool allowTurnUp = false;
    double truePeakCeilingDb = -1.0;
    bool usesLimiterOnBoost = false;
    std::string notes;
};

struct PlatformEvaluation
{
    bool active = false;
    double appliedGainDb = 0.0;
    double predictedTruePeakDbTP = -144.0;
    bool limiterEngaged = false;
    bool headroomWarning = false;
    std::string summaryText;
};

/**
 * Streaming platform loudness normalization model backed exclusively by resources/platforms.json.
 * No platform target numbers are hardcoded in C++.
 */
class PlatformModel
{
public:
    PlatformModel();

    bool loadFromJsonString (const juce::String& jsonText);
    bool loadFromFile (const juce::File& file);
    bool loadEmbeddedDefault();

    const std::vector<PlatformSpec>& getPlatforms() const noexcept { return platforms; }
    int findIndexById (const std::string& id) const noexcept;

    /**
     * Evaluate what a given platform will do to a track with the measured Integrated LUFS & True Peak.
     * Index < 0 or >= platforms.size() corresponds to "Off".
     */
    PlatformEvaluation evaluate (int platformIndex,
                                 double integratedLufs,
                                 bool hasIntegrated,
                                 double truePeakDbTP) const;

    /**
     * Real-time audio-thread safe gain calculation (zero allocations, zero strings).
     */
    void evaluateGainOnly (int platformIndex,
                           double integratedLufs,
                           bool hasIntegrated,
                           double truePeakDbTP,
                           double& outGainDb,
                           double& outCeilingDb,
                           bool& outLimiterEngaged) const noexcept;

private:
    std::vector<PlatformSpec> platforms;
};

} // namespace rare::dsp
