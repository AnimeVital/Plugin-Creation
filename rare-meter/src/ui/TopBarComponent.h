#pragma once

#include "DesignTokens.h"
#include "dsp/PlatformModel.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>

namespace rare::ui
{

/**
 * Top Header & Platform Preview Bar (SPEC sections 4 & 8):
 * - Brand badge ("RARE METER") with custom 3-bar VU emblem
 * - Layout presets: Full, Loudness, Stereo, Spectrum, Reference
 * - Theme toggle: Modern (Pro-Q 3 style) / 8-Bit
 * - In 8-Bit mode: Palette selector (Arcade / Game Boy / Famicom / Amber VFD), CRT toggle, Retro SFX toggle
 * - Streaming Platform Preview buttons: Off, Spotify (Normal/Loud/Quiet), Apple Music, YouTube, Tidal, Amazon, SoundCloud
 */
class TopBarComponent : public juce::Component
{
public:
    TopBarComponent();

    void setTokens (const DesignTokens& newTokens);
    void setLayoutPreset (LayoutPreset preset);
    void setThemeState (ThemeId theme, bool crtEnabled, EightBitPalette palette, bool sfxEnabled);
    void setPlatformState (int platformIndex,
                           const rare::dsp::PlatformModel& model,
                           const rare::dsp::PlatformEvaluation& eval);

    std::function<void (LayoutPreset)> onLayoutPresetChanged;
    std::function<void (ThemeId, bool crtEnabled, EightBitPalette palette, bool sfxEnabled)> onThemeChanged;
    std::function<void (int platformIndex)> onPlatformSelected;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    DesignTokens tokens;
    LayoutPreset currentLayout = LayoutPreset::Full;
    ThemeId currentTheme = ThemeId::Modern;
    EightBitPalette currentPalette = EightBitPalette::ArcadeCrt;
    bool crtGlow = true;
    bool retroSfx = true;

    int selectedPlatformIdx = -1;
    int spotifySubMode = 0; // 0=Normal, 1=Loud, 2=Quiet
    rare::dsp::PlatformEvaluation currentEval {};

    // Row 1 controls: Layout presets + Theme / 8-Bit Retro controls
    std::array<juce::TextButton, 5> layoutBtns;
    juce::TextButton themeBtn { "MODERN" };
    juce::ComboBox paletteBox;
    juce::TextButton crtBtn { "CRT" };
    juce::TextButton sfxBtn { "SFX" };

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
