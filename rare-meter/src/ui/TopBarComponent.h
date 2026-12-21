#pragma once

#include "DesignTokens.h"
#include "dsp/PlatformModel.h"
#include <ui/RareUpdateChecker.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>

namespace rare::ui
{

/**
 * Top Header & Platform Preview Bar (SPEC sections 4 & 8):
 * - Brand badge ("RARE METER")
 * - Layout presets: Full, Loudness, Stereo, Spectrum, Reference
 * - Theme toggle: Modern / 8-Bit (+ CRT Glow toggle in 8-Bit mode)
 * - Streaming Platform Preview buttons: Off, Spotify (Normal/Loud/Quiet), Apple Music, YouTube, Tidal, Amazon, SoundCloud
 * - Prominent PREVIEW badge + plain-English gain summary ("Spotify will turn this down 3.2 dB")
 */
class TopBarComponent : public juce::Component
{
public:
    TopBarComponent();

    void setTokens (const DesignTokens& newTokens);
    void setLayoutPreset (LayoutPreset preset);
    void setThemeState (ThemeId theme, bool crtEnabled);
    void setPlatformState (int platformIndex,
                           const rare::dsp::PlatformModel& model,
                           const rare::dsp::PlatformEvaluation& eval);

    std::function<void (LayoutPreset)> onLayoutPresetChanged;
    std::function<void (ThemeId, bool crtEnabled)> onThemeChanged;
    std::function<void (int platformIndex)> onPlatformSelected;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    DesignTokens tokens;
    LayoutPreset currentLayout = LayoutPreset::Full;
    ThemeId currentTheme = ThemeId::Modern;
    bool crtGlow = true;

    int selectedPlatformIdx = -1;
    int spotifySubMode = 0; // 0=Normal, 1=Loud, 2=Quiet
    rare::dsp::PlatformEvaluation currentEval {};

    // Row 1 controls: Layout presets + Shell + Theme switch
    std::array<juce::TextButton, 5> layoutBtns;
    juce::TextButton shellBtn { "SHELL" };
    juce::TextButton themeBtn { "8-BIT" };
    juce::TextButton crtBtn { "CRT" };
    UpdateControl updateControl { "rare-meter", JucePlugin_VersionString };

    // Row 2 controls: Platform preview buttons + Spotify mode selector
    juce::TextButton offBtn { "Off" };
    juce::TextButton spotifyBtn { "Spotify" };
    juce::ComboBox spotifyModeBox;
    juce::TextButton appleBtn { "Apple Music" };
    juce::TextButton youtubeBtn { "YouTube" };
    juce::TextButton tidalBtn { "Tidal" };
    juce::TextButton amazonBtn { "Amazon" };
    juce::TextButton soundcloudBtn { "SoundCloud" };

    // Cached platform indices from platforms.json
    int idxSpotifyNormal = 0;
    int idxSpotifyLoud = 1;
    int idxSpotifyQuiet = 2;
    int idxApple = 3;
    int idxYoutube = 4;
    int idxTidal = 5;
    int idxAmazon = 6;
    int idxSoundcloud = 7;
};

} // namespace rare::ui
