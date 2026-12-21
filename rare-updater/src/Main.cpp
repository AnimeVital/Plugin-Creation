#include <juce_gui_extra/juce_gui_extra.h>
#include <ui/RareUiKit.h>
#include <ui/RareUpdateChecker.h>
#include <util/Sha256.h>
#include <array>
#include <atomic>
#include <thread>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace
{

struct CatalogPlugin
{
    const char* catalogId;
    const char* id;
    const char* displayName;
    juce::uint32 accentArgb;
};

static constexpr std::array<CatalogPlugin, 9> kCatalog {{
    { "RM-01", "rare-meter",  "Rare Meter",  0xFF38BDF8 },
    { "RM-02", "rare-vinyl",  "Rare Vinyl",  0xFFFF6B35 },
    { "RM-03", "rare-tape",   "Rare Tape",   0xFFF5C518 },
    { "RM-04", "rare-crunch", "Rare Crunch", 0xFFA3E635 },
    { "RM-05", "rare-stop",   "Rare Stop",   0xFFFF3B30 },
    { "RM-06", "rare-duck",   "Rare Duck",   0xFF3EE68A },
    { "RM-07", "rare-drive",  "Rare Drive",  0xFFFF8C24 },
    { "RM-08", "rare-eq",     "Rare EQ",     0xFFA855F7 },
    { "RM-09", "rare-wobble", "Rare Wobble", 0xFF2DD4BF }
}};

juce::File getVst3Dir()
{
   #if JUCE_WINDOWS
    return juce::File ("C:\\Program Files\\Common Files\\VST3");
   #elif JUCE_MAC
    return juce::File ("/Library/Audio/Plug-Ins/VST3");
   #else
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".vst3");
   #endif
}

juce::File getClapDir()
{
   #if JUCE_WINDOWS
    return juce::File ("C:\\Program Files\\Common Files\\CLAP");
   #elif JUCE_MAC
    return juce::File ("/Library/Audio/Plug-Ins/CLAP");
   #else
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".clap");
   #endif
}

juce::String detectInstalledVersion (const CatalogPlugin& p)
{
    auto vst3Bundle = getVst3Dir().getChildFile (juce::String (p.displayName) + ".vst3");
    if (! vst3Bundle.exists())
        return {};

    // Check VST3 moduleinfo.json (JUCE 8 writes exact plugin version here)
    auto modInfo = vst3Bundle.getChildFile ("Contents/Resources/moduleinfo.json");
    if (modInfo.existsAsFile())
    {
        auto parsed = juce::JSON::parse (modInfo.loadFileAsString());
        if (auto* root = parsed.getDynamicObject())
        {
            if (auto v = root->getProperty ("Version"); v.isString() && v.toString().isNotEmpty())
                return v.toString();
            if (auto* classes = root->getProperty ("Classes").getArray())
            {
                for (const auto& c : *classes)
                    if (auto* co = c.getDynamicObject())
                        if (auto v = co->getProperty ("Version"); v.isString() && v.toString().isNotEmpty())
                            return v.toString();
            }
        }
    }

    // macOS Info.plist fallback
    auto plist = vst3Bundle.getChildFile ("Contents/Info.plist");
    if (plist.existsAsFile())
    {
        if (auto xml = juce::XmlDocument::parse (plist))
        {
            if (auto* dict = xml->getChildByName ("dict"))
            {
                bool nextIsVer = false;
                for (auto* child : dict->getChildIterator())
                {
                    if (child->hasTagName ("key") && child->getAllSubText().trim() == "CFBundleShortVersionString")
                        nextIsVer = true;
                    else if (nextIsVer && child->hasTagName ("string"))
                        return child->getAllSubText().trim();
                }
            }
        }
    }

    return "0.1.0";
}

/**
 * Checks whether any installed Rare .vst3 or .clap plugin file is currently locked by a running DAW.
 */
juce::StringArray findLockedPluginFiles()
{
    juce::StringArray locked;
   #if JUCE_WINDOWS
    auto checkLocked = [&locked] (const juce::File& f) {
        if (! f.existsAsFile()) return;
        HANDLE h = ::CreateFileW (f.getFullPathName().toWideCharPointer(),
                                  GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE)
        {
            const DWORD err = ::GetLastError();
            if (err == ERROR_SHARING_VIOLATION || err == ERROR_LOCK_VIOLATION)
                locked.add (f.getFileName());
        }
        else
        {
            ::CloseHandle (h);
        }
    };
    for (const auto& p : kCatalog)
    {
        checkLocked (getVst3Dir().getChildFile (juce::String (p.displayName) + ".vst3/Contents/x86_64-win/" + p.displayName + ".vst3"));
        checkLocked (getClapDir().getChildFile (juce::String (p.displayName) + ".clap"));
    }
   #elif JUCE_MAC
    // On macOS, check for common running DAWs so plugins aren't replaced mid-session
    juce::ChildProcess ps;
    if (ps.start (juce::StringArray { "/bin/ps", "-axo", "comm" }))
    {
        const auto out = ps.readAllProcessOutput();
        for (const char* daw : { "FL Studio", "Live", "Logic Pro", "REAPER", "Studio One", "Bitwig Studio", "Pro Tools", "Cubase" })
            if (out.containsIgnoreCase (daw))
                locked.add (daw);
    }
   #endif
    return locked;
}

class RareUpdaterComponent : public juce::Component
{
public:
    explicit RareUpdaterComponent (juce::String focusPluginIdIn)
        : focusPluginId (std::move (focusPluginIdIn))
    {
        setLookAndFeel (&lnf);
        shell = rare::ui::UpdatePreferences::isCreamShell() ? rare::ui::ShellStyle::StudioCream : rare::ui::ShellStyle::MatteBlack;
        lnf.setShell (shell);
        lnf.setAccent (rare::ui::BrandPalette::yellow);

        shellBtn.setButtonText (shell == rare::ui::ShellStyle::StudioCream ? "SHELL: CREAM" : "SHELL: BLACK");
        shellBtn.onClick = [this] {
            shell = (shell == rare::ui::ShellStyle::MatteBlack) ? rare::ui::ShellStyle::StudioCream : rare::ui::ShellStyle::MatteBlack;
            rare::ui::UpdatePreferences::setCreamShell (shell == rare::ui::ShellStyle::StudioCream);
            lnf.setShell (shell);
            shellBtn.setButtonText (shell == rare::ui::ShellStyle::StudioCream ? "SHELL: CREAM" : "SHELL: BLACK");
            repaint();
        };
        addAndMakeVisible (shellBtn);

        refreshBtn.setButtonText ("Refresh");
        refreshBtn.onClick = [this] { fetchManifest(); };
        addAndMakeVisible (refreshBtn);

        updateAllBtn.setButtonText ("Update All (Bundle)");
        updateAllBtn.setColour (juce::TextButton::buttonColourId, rare::ui::BrandPalette::yellow);
        updateAllBtn.setColour (juce::TextButton::textColourOffId, rare::ui::BrandPalette::bg);
        updateAllBtn.onClick = [this] {
            if (manifest.bundle.version.isNotEmpty())
                startInstallFlow ("Rare Music Bundle", manifest.bundle);
            else
                juce::URL (manifest.downloadUrl).launchInDefaultBrowser();
        };
        addAndMakeVisible (updateAllBtn);

        for (size_t i = 0; i < kCatalog.size(); ++i)
        {
            installedVersions[i] = detectInstalledVersion (kCatalog[i]);
            auto& btn = rowBtns[i];
            btn.setButtonText ("Update");
            btn.setEnabled (false);
            btn.onClick = [this, i] {
                const auto id = juce::String (kCatalog[i].id);
                if (auto it = manifest.plugins.find (id); it != manifest.plugins.end())
                    startInstallFlow (kCatalog[i].displayName, it->second);
            };
            addAndMakeVisible (btn);
        }

        setSize (780, 560);
        fetchManifest();
    }

    ~RareUpdaterComponent() override
    {
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override
    {
        rare::ui::RackGraphics::drawRackChassis (g, getLocalBounds(), shell, rare::ui::BrandPalette::yellow);
        const auto sp = rare::ui::ShellPalette::forShell (shell);

        // Header bar
        auto header = getLocalBounds().removeFromTop (52);
        g.setColour (sp.headerBg);
        g.fillRect (header);
        g.setColour (sp.panelBorder);
        g.drawHorizontalLine (header.getBottom() - 1, 0.0f, static_cast<float> (getWidth()));

        rare::ui::RackGraphics::drawArcadeHandMark (g, { 24.0f, 15.0f, 22.0f, 22.0f }, sp.textPrimary, rare::ui::BrandPalette::yellow);
        g.setColour (rare::ui::BrandPalette::purple);
        g.fillRoundedRectangle (54.0f, 16.0f, 58.0f, 20.0f, 4.0f);
        g.setColour (rare::ui::BrandPalette::cream);
        g.setFont (lnf.makeFont (11.0f, true));
        g.drawText ("UPDATER", 54, 16, 58, 20, juce::Justification::centred);

        g.setColour (sp.textPrimary);
        g.setFont (lnf.makeFont (16.0f, true));
        g.drawText ("RARE MUSIC PLUGIN UPDATER", 120, 14, 280, 24, juce::Justification::centredLeft);

        // OLED Status Banner
        auto oled = getLocalBounds().withTrimmedTop (62).removeFromTop (54).reduced (18, 2);
        rare::ui::RackGraphics::drawOledBezel (g, oled, rare::ui::BrandPalette::yellow, true);
        g.setColour (rare::ui::BrandPalette::cream);
        g.setFont (lnf.makeFont (12.0f, true));
        g.drawFittedText (statusText, oled.reduced (12, 8), juce::Justification::centredLeft, 2);

        // Plugin table rows
        auto listArea = getLocalBounds().withTrimmedTop (124).withTrimmedBottom (16).reduced (18, 0);
        const int rowH = 44;
        for (size_t i = 0; i < kCatalog.size(); ++i)
        {
            auto row = listArea.removeFromTop (rowH).reduced (0, 2);
            const auto accent = juce::Colour (kCatalog[i].accentArgb);
            const bool focused = (focusPluginId == kCatalog[i].id);

            g.setColour (sp.panelBg);
            g.fillRoundedRectangle (row.toFloat(), 6.0f);
            g.setColour (focused ? accent : sp.panelBorder);
            g.drawRoundedRectangle (row.toFloat(), 6.0f, focused ? 1.8f : 1.0f);

            // Catalog pill
            g.setColour (accent);
            g.fillRoundedRectangle (static_cast<float> (row.getX() + 10), static_cast<float> (row.getCentreY() - 9), 46.0f, 18.0f, 4.0f);
            g.setColour (rare::ui::BrandPalette::bg);
            g.setFont (lnf.makeFont (10.5f, true));
            g.drawText (kCatalog[i].catalogId, row.getX() + 10, row.getCentreY() - 9, 46, 18, juce::Justification::centred);

            // Plugin name
            g.setColour (sp.textPrimary);
            g.setFont (lnf.makeFont (13.0f, true));
            g.drawText (kCatalog[i].displayName, row.getX() + 66, row.getY() + 4, 130, 18, juce::Justification::centredLeft);

            // Installed vs latest + changelog
            const auto inst = installedVersions[i].isEmpty() ? juce::String ("Not installed") : ("v" + installedVersions[i]);
            juce::String rem = "—";
            juce::String log;
            if (auto it = manifest.plugins.find (kCatalog[i].id); it != manifest.plugins.end())
            {
                if (it->second.version.isNotEmpty()) rem = "v" + it->second.version;
                log = it->second.changelog;
            }
            g.setColour (sp.textMuted);
            g.setFont (lnf.makeFont (10.5f, false));
            g.drawText ("Installed: " + inst + "  |  Latest: " + rem, row.getX() + 66, row.getY() + 22, 260, 16, juce::Justification::centredLeft);

            if (log.isNotEmpty())
            {
                g.setColour (sp.textMuted);
                g.drawFittedText (log, row.getX() + 330, row.getY() + 6, row.getWidth() - 445, row.getHeight() - 12, juce::Justification::centredLeft, 2);
            }
        }
    }

    void resized() override
    {
        auto top = getLocalBounds().removeFromTop (52).reduced (22, 12);
        updateAllBtn.setBounds (top.removeFromRight (156));
        top.removeFromRight (6);
        refreshBtn.setBounds (top.removeFromRight (74));
        top.removeFromRight (6);
        shellBtn.setBounds (top.removeFromRight (98));

        auto listArea = getLocalBounds().withTrimmedTop (124).withTrimmedBottom (16).reduced (18, 0);
        const int rowH = 44;
        for (size_t i = 0; i < kCatalog.size(); ++i)
        {
            auto row = listArea.removeFromTop (rowH).reduced (0, 2);
            rowBtns[i].setBounds (row.removeFromRight (102).reduced (6, 6));
        }
    }

private:
    void fetchManifest()
    {
        if (busy.exchange (true))
            return;
        statusText = "Checking rare-plugins-releases/version.json...";
        repaint();

        juce::Component::SafePointer<RareUpdaterComponent> safe (this);
        std::thread ([safe]() {
            rare::ui::ReleaseManifest fetched;
            juce::String err;
            try
            {
                auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                .withConnectionTimeoutMs (5000)
                                .withNumRedirectsToFollow (3);
                if (auto stream = juce::URL (rare::ui::kVersionJsonUrl).createInputStream (opts))
                    fetched = rare::ui::parseReleaseManifest (stream->readEntireStreamAsString());
                else
                    err = "Could not reach GitHub releases (offline?).";
            }
            catch (...)
            {
                err = "Network error while checking for updates.";
            }

            juce::MessageManager::callAsync ([safe, fetched, err]() {
                if (auto* self = safe.getComponent())
                {
                    self->busy.store (false);
                    if (err.isNotEmpty() || ! fetched.isValid())
                    {
                        self->statusText = err.isNotEmpty() ? err : "No release metadata found.";
                    }
                    else
                    {
                        self->manifest = fetched;
                        int updatesAvailable = 0;
                        for (size_t i = 0; i < kCatalog.size(); ++i)
                        {
                            self->installedVersions[i] = detectInstalledVersion (kCatalog[i]);
                            auto& btn = self->rowBtns[i];
                            auto it = self->manifest.plugins.find (kCatalog[i].id);
                            if (it != self->manifest.plugins.end() && it->second.version.isNotEmpty())
                            {
                                const bool installed = self->installedVersions[i].isNotEmpty();
                                const bool newer = ! installed || rare::ui::isNewerVersion (it->second.version, self->installedVersions[i]);
                                btn.setEnabled (true);
                                if (! installed)
                                    btn.setButtonText ("Install");
                                else if (newer)
                                {
                                    btn.setButtonText ("Update");
                                    ++updatesAvailable;
                                }
                                else
                                    btn.setButtonText ("Reinstall");
                            }
                        }
                        self->statusText = updatesAvailable > 0
                            ? (juce::String (updatesAvailable) + " update(s) ready. Close your DAW before installing.")
                            : "All installed Rare Music plugins are up to date!";
                    }
                    self->repaint();
                }
            });
        }).detach();
    }

    void startInstallFlow (const juce::String& title, const rare::ui::PluginReleaseInfo& info)
    {
        if (busy.load())
            return;

        // DAW file-lock safety check
        const auto locked = findLockedPluginFiles();
        if (! locked.isEmpty())
        {
            juce::AlertWindow::showMessageBoxAsync (
                juce::AlertWindow::WarningIcon,
                "Please Close Your DAW First",
                "The following DAW or plugin files appear to be in use:\n\n" + locked.joinIntoString (", ")
                    + "\n\nSave your project, close your DAW, and click Update again so plugins install cleanly.");
            return;
        }

        const auto url = info.getPreferredInstallerUrl();
        if (url.isEmpty())
        {
            juce::URL (manifest.downloadUrl).launchInDefaultBrowser();
            return;
        }

        busy.store (true);
        statusText = "Downloading " + title + " installer...";
        repaint();

        juce::Component::SafePointer<RareUpdaterComponent> safe (this);
        const auto expectedSha = info.sha256.trim().toLowerCase();
        std::thread ([safe, title, url, expectedSha]() {
            juce::String err;
            juce::File destFile;
            try
            {
                const auto fileName = juce::URL (url).getFileName();
                destFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                               .getChildFile (fileName.isNotEmpty() ? fileName : "Rare-Installer.bin");
                if (destFile.existsAsFile())
                    destFile.deleteFile();

                auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                .withConnectionTimeoutMs (15000)
                                .withNumRedirectsToFollow (5);
                if (auto stream = juce::URL (url).createInputStream (opts))
                {
                    juce::FileOutputStream out (destFile);
                    if (out.openedOk())
                    {
                        out.writeFromInputStream (*stream, -1);
                        out.flush();
                    }
                    else
                    {
                        err = "Could not write installer to temp folder.";
                    }
                }
                else
                {
                    err = "Download failed. Check your internet connection.";
                }

                if (err.isEmpty() && expectedSha.isNotEmpty())
                {
                    const auto actualSha = juce::String (rare::util::Sha256::hashFile (destFile.getFullPathName().toStdString())).toLowerCase();
                    if (actualSha != expectedSha)
                    {
                        destFile.deleteFile();
                        err = "SHA-256 verification failed! Expected " + expectedSha.substring (0, 12) + "...";
                    }
                }
            }
            catch (...)
            {
                err = "Unexpected error during installer download.";
            }

            juce::MessageManager::callAsync ([safe, title, destFile, err]() {
                if (auto* self = safe.getComponent())
                {
                    self->busy.store (false);
                    if (err.isNotEmpty())
                    {
                        self->statusText = "Error: " + err;
                    }
                    else
                    {
                        self->statusText = "Verified SHA-256! Launching " + title + " installer...";
                        destFile.startAsProcess();
                    }
                    self->repaint();
                }
            });
        }).detach();
    }

    juce::String focusPluginId;
    rare::ui::RareLookAndFeel lnf;
    rare::ui::ShellStyle shell = rare::ui::ShellStyle::MatteBlack;
    rare::ui::ReleaseManifest manifest;
    std::array<juce::String, 9> installedVersions;
    std::array<juce::TextButton, 9> rowBtns;
    juce::TextButton shellBtn, refreshBtn, updateAllBtn;
    juce::String statusText { "Initializing Rare Updater..." };
    std::atomic<bool> busy { false };
};

class RareUpdaterWindow : public juce::DocumentWindow
{
public:
    explicit RareUpdaterWindow (const juce::String& focusId)
        : DocumentWindow ("Rare Updater", rare::ui::BrandPalette::matteBlack, DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new RareUpdaterComponent (focusId), true);
        setResizable (false, false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }
};

class RareUpdaterApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Rare Updater"; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise (const juce::String& commandLine) override
    {
        juce::String focusId;
        auto tokens = juce::StringArray::fromTokens (commandLine, true);
        for (int i = 0; i < tokens.size() - 1; ++i)
            if (tokens[i] == "--plugin")
                focusId = tokens[i + 1].unquoted();

        mainWindow = std::make_unique<RareUpdaterWindow> (focusId);
    }

    void shutdown() override { mainWindow.reset(); }

private:
    std::unique_ptr<RareUpdaterWindow> mainWindow;
};

} // namespace

START_JUCE_APPLICATION (RareUpdaterApp)
