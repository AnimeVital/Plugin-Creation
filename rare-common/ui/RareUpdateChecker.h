#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <atomic>
#include <map>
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

struct PluginReleaseInfo
{
    juce::String id;
    juce::String version;
    juce::String changelog;
    juce::String sha256;
    juce::String winSetupUrl;
    juce::String macPkgUrl;
    juce::String bundleWinUrl;

    juce::String getPreferredInstallerUrl() const
    {
       #if JUCE_WINDOWS
        if (winSetupUrl.isNotEmpty()) return winSetupUrl;
        if (bundleWinUrl.isNotEmpty()) return bundleWinUrl;
       #elif JUCE_MAC
        if (macPkgUrl.isNotEmpty()) return macPkgUrl;
       #endif
        return {};
    }
};

struct ReleaseManifest
{
    juce::String downloadUrl { kPluginsPageUrl };
    PluginReleaseInfo bundle;
    std::map<juce::String, PluginReleaseInfo> plugins;

    bool isValid() const noexcept { return ! plugins.empty() || bundle.version.isNotEmpty(); }
};

/**
 * Parses both legacy PR #4 version.json ("plugins": { "rare-vinyl": "0.2.0" })
 * and the extended v0.3.0 schema ("plugins": { "rare-vinyl": { "version": "...", ... } }, "bundle": { ... }).
 */
inline ReleaseManifest parseReleaseManifest (const juce::String& jsonText)
{
    ReleaseManifest manifest;
    const auto parsed = juce::JSON::parse (jsonText);
    auto* rootObj = parsed.getDynamicObject();
    if (rootObj == nullptr)
        return manifest;

    if (auto dl = rootObj->getProperty ("downloadUrl"); dl.isString() && dl.toString().isNotEmpty())
        manifest.downloadUrl = dl.toString();

    const auto rootVer = rootObj->getProperty ("version").toString();

    auto parseEntry = [&] (const juce::String& id, const juce::var& val) -> PluginReleaseInfo {
        PluginReleaseInfo info;
        info.id = id;
        if (val.isString())
        {
            info.version = val.toString();
        }
        else if (auto* obj = val.getDynamicObject())
        {
            info.version      = obj->getProperty ("version").toString();
            info.changelog    = obj->getProperty ("changelog").toString();
            info.sha256       = obj->getProperty ("sha256").toString();
            info.winSetupUrl  = obj->getProperty ("win_setup_url").toString();
            info.macPkgUrl    = obj->getProperty ("mac_pkg_url").toString();
            info.bundleWinUrl = obj->getProperty ("bundle_win_url").toString();
        }
        if (info.version.isEmpty())
            info.version = rootVer;
        return info;
    };

    if (auto bundleVar = rootObj->getProperty ("bundle"); ! bundleVar.isVoid())
        manifest.bundle = parseEntry ("rare-bundle", bundleVar);

    if (auto* pluginsObj = rootObj->getProperty ("plugins").getDynamicObject())
    {
        for (const auto& prop : pluginsObj->getProperties())
        {
            const auto key = prop.name.toString();
            manifest.plugins[key] = parseEntry (key, prop.value);
        }
    }

    return manifest;
}

/**
 * Locates the standalone Rare Updater binary if installed on Windows or macOS.
 */
inline juce::File findInstalledRareUpdater()
{
   #if JUCE_WINDOWS
    const juce::File winStd ("C:\\Program Files\\Rare Music\\Rare Updater.exe");
    if (winStd.existsAsFile())
        return winStd;
    auto sibling = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                       .getParentDirectory().getChildFile ("Rare Updater.exe");
    if (sibling.existsAsFile())
        return sibling;
   #elif JUCE_MAC
    const juce::File macStd ("/Applications/Rare Updater.app");
    if (macStd.exists())
        return macStd;
    auto sibling = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                       .getParentDirectory().getChildFile ("Rare Updater.app");
    if (sibling.exists())
        return sibling;
   #endif
    return {};
}

inline bool launchUpdaterOrDownload (const juce::String& pluginId,
                                     const PluginReleaseInfo& info,
                                     const juce::String& fallbackUrl = kPluginsPageUrl)
{
    auto updater = findInstalledRareUpdater();
    if (updater.exists())
    {
       #if JUCE_MAC
        juce::ChildProcess proc;
        if (proc.start (juce::StringArray { "/usr/bin/open", "-a", updater.getFullPathName(), "--args", "--plugin", pluginId }))
            return true;
       #else
        if (updater.startAsProcess ("--plugin " + pluginId))
            return true;
       #endif
    }

    const auto directUrl = info.getPreferredInstallerUrl();
    if (directUrl.isNotEmpty())
        return juce::URL (directUrl).launchInDefaultBrowser();

    return juce::URL (fallbackUrl.isNotEmpty() ? fallbackUrl : juce::String (kPluginsPageUrl)).launchInDefaultBrowser();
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
        catch (...) { return true; }
    }

    static void setCheckEnabled (bool enabled)
    {
        try
        {
            juce::PropertiesFile props (makeOptions());
            props.setValue ("checkForUpdates", enabled);
            props.saveIfNeeded();
        }
        catch (...) {}
    }

    static bool isCreamShell()
    {
        try
        {
            juce::PropertiesFile props (makeOptions());
            return props.getValue ("shellStyle", "matte-black") == "studio-cream";
        }
        catch (...) { return false; }
    }

    static void setCreamShell (bool cream)
    {
        try
        {
            juce::PropertiesFile props (makeOptions());
            props.setValue ("shellStyle", cream ? "studio-cream" : "matte-black");
            props.saveIfNeeded();
        }
        catch (...) {}
    }
};

/**
 * Header bar update pills for all 9 Rare Music plugins:
 * - Tools Purple (#7B3FC4) "UPD" toggle/menu pill.
 * - Clickable Rare Yellow (#F5C518) "↑ UPDATE vX.Y" pill when a newer version is available.
 * - Clicking "↑ UPDATE" launches local Rare Updater if installed, else opens the OS installer URL
 *   (fallback: https://raremusic.net/plugins/).
 * - Zero impact on APVTS parameter IDs or DAW state.
 */
class UpdateControl : public juce::Component
{
public:
    UpdateControl (juce::String pluginIdIn, juce::String currentVersionIn)
        : pluginId (std::move (pluginIdIn)),
          currentVersion (std::move (currentVersionIn))
    {
        updateBtn.setButtonText (juce::String::fromUTF8 ("\xE2\x86\x91 UPDATE"));
        updateBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xFFF5C518));
        updateBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xFFF5C518));
        updateBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xFF080808));
        updateBtn.setColour (juce::TextButton::textColourOnId, juce::Colour (0xFF080808));
        updateBtn.setTooltip ("Update available — click to launch Rare Updater or download latest installer");
        updateBtn.onClick = [this] {
            launchUpdaterOrDownload (pluginId, availableInfo, manifestDownloadUrl);
        };
        updateBtn.setVisible (false);
        addAndMakeVisible (updateBtn);

        prefsBtn.setButtonText ("UPD");
        prefsBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xFF7B3FC4));
        prefsBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xFF7B3FC4));
        prefsBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xFFEADFC2));
        prefsBtn.setColour (juce::TextButton::textColourOnId, juce::Colour (0xFFEADFC2));
        prefsBtn.setTooltip ("Rare Updater & update check settings");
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
            PluginReleaseInfo foundInfo;
            juce::String dlUrl (kPluginsPageUrl);
            try
            {
                auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                .withConnectionTimeoutMs (kUpdateTimeoutMs)
                                .withNumRedirectsToFollow (3);
                if (auto stream = juce::URL (kVersionJsonUrl).createInputStream (opts))
                {
                    const auto body = stream->readEntireStreamAsString();
                    const auto manifest = parseReleaseManifest (body);
                    dlUrl = manifest.downloadUrl;
                    if (auto it = manifest.plugins.find (idCopy); it != manifest.plugins.end())
                        foundInfo = it->second;
                    else if (manifest.bundle.version.isNotEmpty())
                        foundInfo = manifest.bundle;
                }
            }
            catch (...)
            {
                // Fail silently when offline or on any network/parse error.
            }

            juce::MessageManager::callAsync ([safeThis, foundInfo, dlUrl, verCopy]() {
                if (auto* self = safeThis.getComponent())
                {
                    self->checkRunning.store (false);
                    self->manifestDownloadUrl = dlUrl;
                    if (UpdatePreferences::isCheckEnabled()
                        && foundInfo.version.isNotEmpty()
                        && isNewerVersion (foundInfo.version, verCopy))
                    {
                        self->availableInfo = foundInfo;
                        auto shortVer = foundInfo.version;
                        if (shortVer.startsWithIgnoreCase ("v"))
                            shortVer = shortVer.substring (1);
                        self->updateBtn.setButtonText (juce::String::fromUTF8 ("\xE2\x86\x91 UPDATE v") + shortVer);
                        if (foundInfo.changelog.isNotEmpty())
                            self->updateBtn.setTooltip ("v" + shortVer + ": " + foundInfo.changelog);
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
            updateBtn.setBounds (r.removeFromRight (juce::jmin (116, r.getWidth())));
        }
    }

private:
    void showPrefsMenu()
    {
        const bool enabled = UpdatePreferences::isCheckEnabled();
        const bool hasUpdater = findInstalledRareUpdater().exists();

        juce::PopupMenu menu;
        menu.addSectionHeader (pluginId + " v" + currentVersion);
        menu.addItem (1, "Check for updates on open", true, enabled);
        menu.addSeparator();
        menu.addItem (2, hasUpdater ? "Launch Rare Updater" : "Download Latest Installer");
        menu.addItem (3, "Open raremusic.net/plugins/");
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
                                    launchUpdaterOrDownload (pluginId, availableInfo, manifestDownloadUrl);
                                }
                                else if (result == 3)
                                {
                                    juce::URL (kPluginsPageUrl).launchInDefaultBrowser();
                                }
                            });
    }

    juce::String pluginId;
    juce::String currentVersion;
    juce::String manifestDownloadUrl { kPluginsPageUrl };
    PluginReleaseInfo availableInfo;
    std::atomic<bool> checkRunning { false };
    juce::TextButton updateBtn;
    juce::TextButton prefsBtn;
};

} // namespace rare::ui
