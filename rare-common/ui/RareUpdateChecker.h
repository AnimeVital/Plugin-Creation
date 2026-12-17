#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <atomic>
#include <memory>
#include <thread>

namespace rare::ui
{

inline constexpr const char* kVersionJsonUrl =
    "https://raw.githubusercontent.com/AnimeVital/rare-plugins-releases/main/version.json";
inline constexpr const char* kPluginsPageUrl =
    "https://raremusic.net/plugins/";
inline constexpr int kUpdateTimeoutMs = 3000;

inline std::array<int, 3> parseSemver (const juce::String& versionText)
{
    auto clean = versionText.trim();
    if (clean.startsWithIgnoreCase ("v"))
        clean = clean.substring (1);
    auto dash = clean.indexOfChar ('-');
    if (dash >= 0)
        clean = clean.substring (0, dash);

    auto tokens = juce::StringArray::fromTokens (clean, ".", "");
    std::array<int, 3> parts { 0, 0, 0 };
    for (int i = 0; i < 3 && i < tokens.size(); ++i)
        parts[static_cast<size_t> (i)] = tokens[i].getIntValue();
    return parts;
}

inline bool isNewerVersion (const juce::String& remoteVersion, const juce::String& currentVersion)
{
    const auto r = parseSemver (remoteVersion);
    const auto c = parseSemver (currentVersion);
    return r > c;
}

class UpdatePreferences
{
public:
    static juce::PropertiesFile::Options makeOptions()
    {
        juce::PropertiesFile::Options opts;
        opts.applicationName = "RarePlugins";
        opts.filenameSuffix = ".settings";
        opts.folderName = "Rare Music";
        opts.osxLibrarySubFolder = "Application Support";
        return opts;
    }

    static bool isCheckEnabled()
    {
        try
        {
            juce::PropertiesFile props (makeOptions());
            return props.getBoolValue ("checkForUpdates", true);
        }
        catch (...)
        {
            return true;
        }
    }

    static void setCheckEnabled (bool enabled)
    {
        try
        {
            juce::PropertiesFile props (makeOptions());
            props.setValue ("checkForUpdates", enabled);
            props.saveIfNeeded();
        }
        catch (...)
        {
        }
    }
};

/**
 * Compact header bar control for all Rare Music plugins:
 * - On open (if enabled), fetches version.json on a background thread with a 3s timeout.
 * - Never blocks audio or UI; fails silently when offline or on any error.
 * - Shows a small "Update available" button opening https://raremusic.net/plugins/ when newer.
 * - Includes a small "?" / gear-style "UPD" menu button to toggle update checks on/off
 *   without touching any APVTS parameter IDs.
 */
class UpdateControl : public juce::Component
{
public:
    UpdateControl (juce::String pluginIdIn, juce::String currentVersionIn)
        : pluginId (std::move (pluginIdIn)),
          currentVersion (std::move (currentVersionIn))
    {
        updateBtn.setButtonText ("Update available");
        updateBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xFFF5C518));
        updateBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xFF080808));
        updateBtn.setTooltip ("A newer version is available at raremusic.net/plugins/");
        updateBtn.onClick = [] {
            juce::URL (kPluginsPageUrl).launchInDefaultBrowser();
        };
        updateBtn.setVisible (false);
        addAndMakeVisible (updateBtn);

        prefsBtn.setButtonText ("UPD");
        prefsBtn.setTooltip ("Update check settings");
        prefsBtn.onClick = [this] { showPrefsMenu(); };
        addAndMakeVisible (prefsBtn);

        if (UpdatePreferences::isCheckEnabled())
            triggerCheck();
    }

    void triggerCheck()
    {
        if (checkRunning.exchange (true))
            return;

        juce::Component::SafePointer<UpdateControl> safeThis (this);
        const auto idCopy = pluginId;
        const auto verCopy = currentVersion;

        std::thread ([safeThis, idCopy, verCopy]() {
            juce::String latestVersion;
            try
            {
                auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                .withConnectionTimeoutMs (kUpdateTimeoutMs)
                                .withNumRedirectsToFollow (3);
                if (auto stream = juce::URL (kVersionJsonUrl).createInputStream (opts))
                {
                    const auto body = stream->readEntireStreamAsString();
                    const auto parsed = juce::JSON::parse (body);
                    if (auto* rootObj = parsed.getDynamicObject())
                    {
                        if (auto* pluginsObj = rootObj->getProperty ("plugins").getDynamicObject())
                        {
                            const auto v = pluginsObj->getProperty (idCopy);
                            if (v.isString())
                                latestVersion = v.toString();
                        }
                        if (latestVersion.isEmpty())
                        {
                            const auto v = rootObj->getProperty ("version");
                            if (v.isString())
                                latestVersion = v.toString();
                        }
                    }
                }
            }
            catch (...)
            {
                // Fail silently when offline or on any network/parse error.
            }

            juce::MessageManager::callAsync ([safeThis, latestVersion, verCopy]() {
                if (auto* self = safeThis.getComponent())
                {
                    self->checkRunning.store (false);
                    if (UpdatePreferences::isCheckEnabled()
                        && latestVersion.isNotEmpty()
                        && isNewerVersion (latestVersion, verCopy))
                    {
                        self->availableVersion = latestVersion;
                        self->updateBtn.setVisible (true);
                        self->resized();
                        self->repaint();
                    }
                }
            });
        }).detach();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        prefsBtn.setBounds (r.removeFromRight (38));
        if (updateBtn.isVisible())
        {
            r.removeFromRight (4);
            updateBtn.setBounds (r.removeFromRight (juce::jmin (128, r.getWidth())));
        }
    }

private:
    void showPrefsMenu()
    {
        const bool enabled = UpdatePreferences::isCheckEnabled();
        juce::PopupMenu menu;
        menu.addSectionHeader (pluginId + " v" + currentVersion);
        menu.addItem (1, "Check for updates on open", true, enabled);
        menu.addSeparator();
        menu.addItem (2, "Open raremusic.net/plugins/");
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&prefsBtn),
                            [this, enabled] (int result) {
                                if (result == 1)
                                {
                                    const bool next = ! enabled;
                                    UpdatePreferences::setCheckEnabled (next);
                                    if (! next)
                                    {
                                        updateBtn.setVisible (false);
                                        resized();
                                    }
                                    else
                                    {
                                        triggerCheck();
                                    }
                                }
                                else if (result == 2)
                                {
                                    juce::URL (kPluginsPageUrl).launchInDefaultBrowser();
                                }
                            });
    }

    juce::String pluginId;
    juce::String currentVersion;
    juce::String availableVersion;
    std::atomic<bool> checkRunning { false };
    juce::TextButton updateBtn;
    juce::TextButton prefsBtn;
};

} // namespace rare::ui
