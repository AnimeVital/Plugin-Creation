#include "PlatformModel.h"
#include "RareMeterAssets.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace rare::dsp
{

namespace
{
std::string formatDb1 (double val)
{
    std::ostringstream oss;
    oss << std::fixed << std::setprecision (1) << val;
    return oss.str();
}
} // namespace

PlatformModel::PlatformModel()
{
    loadEmbeddedDefault();
}

bool PlatformModel::loadEmbeddedDefault()
{
    const juce::String jsonText = juce::String::fromUTF8 (RareMeterAssets::platforms_json,
                                                          RareMeterAssets::platforms_jsonSize);
    return loadFromJsonString (jsonText);
}

bool PlatformModel::loadFromFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;
    return loadFromJsonString (file.loadFileAsString());
}

bool PlatformModel::loadFromJsonString (const juce::String& jsonText)
{
    const auto parsed = juce::JSON::parse (jsonText);
    if (! parsed.isObject())
        return false;

    const auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return false;

    const auto arrVar = root->getProperty ("platforms");
    if (! arrVar.isArray())
        return false;

    std::vector<PlatformSpec> loaded;
    for (const auto& item : *arrVar.getArray())
    {
        if (const auto* obj = item.getDynamicObject())
        {
            PlatformSpec p;
            p.id = obj->getProperty ("id").toString().toStdString();
            p.name = obj->getProperty ("name").toString().toStdString();
            p.mode = obj->getProperty ("mode").toString().toStdString();
            p.group = obj->getProperty ("group").toString().toStdString();
            p.normalizes = static_cast<bool> (obj->getProperty ("normalizes"));
            p.targetLufs = static_cast<double> (obj->getProperty ("targetLufs"));
            p.allowTurnUp = static_cast<bool> (obj->getProperty ("allowTurnUp"));
            p.truePeakCeilingDb = static_cast<double> (obj->getProperty ("truePeakCeilingDb"));
            p.usesLimiterOnBoost = static_cast<bool> (obj->getProperty ("usesLimiterOnBoost"));
            p.notes = obj->getProperty ("notes").toString().toStdString();

            if (! p.id.empty() && ! p.name.empty())
                loaded.push_back (std::move (p));
        }
    }

    if (loaded.empty())
        return false;

    platforms = std::move (loaded);
    return true;
}

int PlatformModel::findIndexById (const std::string& id) const noexcept
{
    for (size_t i = 0; i < platforms.size(); ++i)
    {
        if (platforms[i].id == id)
            return static_cast<int> (i);
    }
    return -1;
}

PlatformEvaluation PlatformModel::evaluate (int platformIndex,
                                            double integratedLufs,
                                            bool hasIntegrated,
                                            double truePeakDbTP) const
{
    PlatformEvaluation ev;
    if (platformIndex < 0 || static_cast<size_t> (platformIndex) >= platforms.size())
    {
        ev.active = false;
        ev.appliedGainDb = 0.0;
        ev.predictedTruePeakDbTP = truePeakDbTP;
        ev.summaryText = "Preview Off — bit-identical pass-through (0.0 dB)";
        return ev;
    }

    const auto& p = platforms[static_cast<size_t> (platformIndex)];
    ev.active = true;

    if (! p.normalizes)
    {
        ev.appliedGainDb = 0.0;
        ev.predictedTruePeakDbTP = truePeakDbTP;
        ev.headroomWarning = (truePeakDbTP > p.truePeakCeilingDb + 0.05);
        ev.summaryText = p.name + " applies no loudness normalization (0.0 dB)";
        if (ev.headroomWarning)
            ev.summaryText += " — True Peak exceeds " + formatDb1 (p.truePeakCeilingDb) + " dBTP";
        return ev;
    }

    if (! hasIntegrated || integratedLufs <= -70.0)
    {
        ev.appliedGainDb = 0.0;
        ev.predictedTruePeakDbTP = truePeakDbTP;
        ev.summaryText = p.name + " (target " + formatDb1 (p.targetLufs) + " LUFS) — play audio to measure";
        return ev;
    }

    double desiredGain = p.targetLufs - integratedLufs;

    if (desiredGain > 0.0 && ! p.allowTurnUp)
    {
        ev.appliedGainDb = 0.0;
        ev.predictedTruePeakDbTP = truePeakDbTP;
        ev.headroomWarning = (truePeakDbTP > p.truePeakCeilingDb + 0.05);
        ev.summaryText = p.name + " leaves this unchanged (down-only, "
                       + formatDb1 (desiredGain) + " LU below " + formatDb1 (p.targetLufs) + " LUFS)";
        return ev;
    }

    double finalGain = desiredGain;
    const double predictedUnclampedTp = (truePeakDbTP > -140.0) ? (truePeakDbTP + desiredGain) : -144.0;

    if (desiredGain > 0.0 && truePeakDbTP > -140.0 && predictedUnclampedTp > p.truePeakCeilingDb)
    {
        if (p.usesLimiterOnBoost)
        {
            // Platform boosts to target and engages its limiter at truePeakCeilingDb
            ev.limiterEngaged = true;
            ev.predictedTruePeakDbTP = p.truePeakCeilingDb;
        }
        else
        {
            // Platform caps positive gain so peaks never exceed truePeakCeilingDb
            finalGain = std::max (0.0, p.truePeakCeilingDb - truePeakDbTP);
            ev.predictedTruePeakDbTP = truePeakDbTP + finalGain;
        }
    }
    else
    {
        ev.predictedTruePeakDbTP = predictedUnclampedTp;
    }

    ev.appliedGainDb = finalGain;
    ev.headroomWarning = (ev.predictedTruePeakDbTP > p.truePeakCeilingDb + 0.05);

    if (std::abs (finalGain) < 0.05)
    {
        ev.summaryText = p.name + " will leave this unchanged (0.0 dB)";
    }
    else if (finalGain < 0.0)
    {
        ev.summaryText = p.name + " will turn this down " + formatDb1 (-finalGain) + " dB";
    }
    else
    {
        ev.summaryText = p.name + " will turn this up " + formatDb1 (finalGain) + " dB";
        if (ev.limiterEngaged)
            ev.summaryText += " (limiter active at " + formatDb1 (p.truePeakCeilingDb) + " dBTP)";
        else if (finalGain < desiredGain - 0.05)
            ev.summaryText += " (capped at " + formatDb1 (p.truePeakCeilingDb) + " dBTP)";
    }

    return ev;
}

void PlatformModel::evaluateGainOnly (int platformIndex,
                                      double integratedLufs,
                                      bool hasIntegrated,
                                      double truePeakDbTP,
                                      double& outGainDb,
                                      double& outCeilingDb,
                                      bool& outLimiterEngaged) const noexcept
{
    outGainDb = 0.0;
    outCeilingDb = 0.0;
    outLimiterEngaged = false;

    if (platformIndex < 0 || static_cast<size_t> (platformIndex) >= platforms.size())
        return;

    const auto& p = platforms[static_cast<size_t> (platformIndex)];
    outCeilingDb = p.truePeakCeilingDb;

    if (! p.normalizes || ! hasIntegrated || integratedLufs <= -70.0)
        return;

    const double desiredGain = p.targetLufs - integratedLufs;
    if (desiredGain > 0.0 && ! p.allowTurnUp)
        return;

    double finalGain = desiredGain;
    const double predictedTp = (truePeakDbTP > -140.0) ? (truePeakDbTP + desiredGain) : -144.0;

    if (desiredGain > 0.0 && truePeakDbTP > -140.0 && predictedTp > p.truePeakCeilingDb)
    {
        if (p.usesLimiterOnBoost)
            outLimiterEngaged = true;
        else
            finalGain = std::max (0.0, p.truePeakCeilingDb - truePeakDbTP);
    }

    outGainDb = finalGain;
}

} // namespace rare::dsp
