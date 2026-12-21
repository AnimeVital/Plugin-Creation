#include "TopBarComponent.h"
#include "RareLookAndFeel.h"
#include "themes/ModernTheme.h"

namespace rare::ui
{

TopBarComponent::TopBarComponent()
{
    tokens = makeModernTheme();

    const char* presetNames[5] = { "Full", "Loudness", "Stereo", "Spectrum", "Reference" };
    for (int i = 0; i < 5; ++i)
    {
        auto& b = layoutBtns[static_cast<size_t> (i)];
        b.setButtonText (presetNames[i]);
        b.onClick = [this, i]
        {
            currentLayout = static_cast<LayoutPreset> (i);
            setLayoutPreset (currentLayout);
            if (onLayoutPresetChanged)
                onLayoutPresetChanged (currentLayout);
        };
        addAndMakeVisible (b);
    }

    shellBtn.setButtonText (UpdatePreferences::isCreamShell() ? "CREAM" : "BLACK");
    shellBtn.setTooltip ("Switch Rare Rack shell between Matte-Black and Studio Cream");
    shellBtn.onClick = [this]
    {
        const bool nextCream = ! UpdatePreferences::isCreamShell();
        UpdatePreferences::setCreamShell (nextCream);
        shellBtn.setButtonText (nextCream ? "CREAM" : "BLACK");
        if (onThemeChanged)
            onThemeChanged (currentTheme, crtGlow);
    };
    addAndMakeVisible (shellBtn);

    themeBtn.onClick = [this]
    {
        currentTheme = (currentTheme == ThemeId::Modern) ? ThemeId::EightBit : ThemeId::Modern;
        setThemeState (currentTheme, crtGlow);
        if (onThemeChanged)
            onThemeChanged (currentTheme, crtGlow);
    };
    addAndMakeVisible (themeBtn);
    addAndMakeVisible (updateControl);

    crtBtn.setClickingTogglesState (true);
    crtBtn.setToggleState (true, juce::dontSendNotification);
    crtBtn.onClick = [this]
    {
        crtGlow = crtBtn.getToggleState();
        if (onThemeChanged)
            onThemeChanged (currentTheme, crtGlow);
    };
    addAndMakeVisible (crtBtn);

    auto wirePlatBtn = [this] (juce::TextButton& btn, std::function<int()> getIdx)
    {
        btn.onClick = [this, getIdx]
        {
            const int idx = getIdx();
            if (onPlatformSelected)
                onPlatformSelected (idx);
        };
        addAndMakeVisible (btn);
    };

    wirePlatBtn (offBtn, [] { return -1; });
    wirePlatBtn (spotifyBtn, [this]
    {
        if (spotifySubMode == 1) return idxSpotifyLoud;
        if (spotifySubMode == 2) return idxSpotifyQuiet;
        return idxSpotifyNormal;
    });

    spotifyModeBox.addItem ("Norm -14", 1);
    spotifyModeBox.addItem ("Loud -11", 2);
    spotifyModeBox.addItem ("Quiet -19", 3);
    spotifyModeBox.setSelectedId (1, juce::dontSendNotification);
    spotifyModeBox.onChange = [this]
    {
        spotifySubMode = spotifyModeBox.getSelectedId() - 1;
        if (selectedPlatformIdx == idxSpotifyNormal || selectedPlatformIdx == idxSpotifyLoud || selectedPlatformIdx == idxSpotifyQuiet)
        {
            const int idx = (spotifySubMode == 1) ? idxSpotifyLoud : ((spotifySubMode == 2) ? idxSpotifyQuiet : idxSpotifyNormal);
            if (onPlatformSelected)
                onPlatformSelected (idx);
        }
    };
    addAndMakeVisible (spotifyModeBox);

    wirePlatBtn (appleBtn,      [this] { return idxApple; });
    wirePlatBtn (youtubeBtn,    [this] { return idxYoutube; });
    wirePlatBtn (tidalBtn,      [this] { return idxTidal; });
    wirePlatBtn (amazonBtn,     [this] { return idxAmazon; });
    wirePlatBtn (soundcloudBtn, [this] { return idxSoundcloud; });

    setLayoutPreset (LayoutPreset::Full);
    setThemeState (ThemeId::Modern, true);
}

void TopBarComponent::setTokens (const DesignTokens& newTokens)
{
    tokens = newTokens;
    for (auto* btn : { &spotifyBtn, &appleBtn, &youtubeBtn, &tidalBtn, &amazonBtn, &soundcloudBtn })
        btn->setColour (juce::TextButton::buttonOnColourId, tokens.accentPreview);
    offBtn.setColour (juce::TextButton::buttonOnColourId, tokens.meterSafe);
    repaint();
}

void TopBarComponent::setLayoutPreset (LayoutPreset preset)
{
    currentLayout = preset;
    for (int i = 0; i < 5; ++i)
        layoutBtns[static_cast<size_t> (i)].setToggleState (i == static_cast<int> (preset), juce::dontSendNotification);
}

void TopBarComponent::setThemeState (ThemeId theme, bool crtEnabled)
{
    currentTheme = theme;
    crtGlow = crtEnabled;
    themeBtn.setButtonText (theme == ThemeId::Modern ? "Modern" : "8-BIT");
    themeBtn.setToggleState (theme == ThemeId::EightBit, juce::dontSendNotification);
    crtBtn.setVisible (theme == ThemeId::EightBit);
    crtBtn.setToggleState (crtEnabled, juce::dontSendNotification);
    resized();
}

void TopBarComponent::setPlatformState (int platformIndex,
                                        const rare::dsp::PlatformModel& model,
                                        const rare::dsp::PlatformEvaluation& eval)
{
    selectedPlatformIdx = platformIndex;
    currentEval = eval;

    idxSpotifyNormal = model.findIndexById ("spotify_normal");
    idxSpotifyLoud   = model.findIndexById ("spotify_loud");
    idxSpotifyQuiet  = model.findIndexById ("spotify_quiet");
    idxApple         = model.findIndexById ("apple_music");
    idxYoutube       = model.findIndexById ("youtube");
    idxTidal         = model.findIndexById ("tidal");
    idxAmazon        = model.findIndexById ("amazon_music");
    idxSoundcloud    = model.findIndexById ("soundcloud");

    const bool isSpot = (platformIndex == idxSpotifyNormal || platformIndex == idxSpotifyLoud || platformIndex == idxSpotifyQuiet);
    if (platformIndex == idxSpotifyNormal) spotifySubMode = 0;
    else if (platformIndex == idxSpotifyLoud) spotifySubMode = 1;
    else if (platformIndex == idxSpotifyQuiet) spotifySubMode = 2;
    spotifyModeBox.setSelectedId (spotifySubMode + 1, juce::dontSendNotification);

    offBtn.setToggleState (platformIndex < 0, juce::dontSendNotification);
    spotifyBtn.setToggleState (isSpot, juce::dontSendNotification);
    appleBtn.setToggleState (platformIndex == idxApple, juce::dontSendNotification);
    youtubeBtn.setToggleState (platformIndex == idxYoutube, juce::dontSendNotification);
    tidalBtn.setToggleState (platformIndex == idxTidal, juce::dontSendNotification);
    amazonBtn.setToggleState (platformIndex == idxAmazon, juce::dontSendNotification);
    soundcloudBtn.setToggleState (platformIndex == idxSoundcloud, juce::dontSendNotification);
}

void TopBarComponent::resized()
{
    auto area = getLocalBounds().reduced (10, 6);

    // Row 1: Brand (left) | Layout Presets (center) | Update + Shell + Theme + CRT (right)
    auto row1 = area.removeFromTop (24);
    row1.removeFromLeft (236); // Arcade hand + RM-01 + RARE METER + v0.3.0

    if (crtBtn.isVisible())
    {
        crtBtn.setBounds (row1.removeFromRight (40));
        row1.removeFromRight (4);
    }
    themeBtn.setBounds (row1.removeFromRight (64));
    row1.removeFromRight (4);
    shellBtn.setBounds (row1.removeFromRight (58));
    row1.removeFromRight (4);
    updateControl.setBounds (row1.removeFromRight (158));
    row1.removeFromRight (6);

    const int presetW = 64;
    const int totalPresetsW = 5 * presetW + 16;
    auto presetArea = row1.withSizeKeepingCentre (std::min (totalPresetsW, row1.getWidth()), 24);
    for (int i = 0; i < 5; ++i)
    {
        layoutBtns[static_cast<size_t> (i)].setBounds (presetArea.removeFromLeft (presetW));
        presetArea.removeFromLeft (4);
    }

    area.removeFromTop (6);

    // Row 2: Platform preview buttons (left) | Plain-English summary + PREVIEW badge (right)
    auto row2 = area.removeFromTop (24);
    offBtn.setBounds (row2.removeFromLeft (40));
    row2.removeFromLeft (4);
    spotifyBtn.setBounds (row2.removeFromLeft (60));
    row2.removeFromLeft (2);
    spotifyModeBox.setBounds (row2.removeFromLeft (78));
    row2.removeFromLeft (4);
    appleBtn.setBounds (row2.removeFromLeft (84));
    row2.removeFromLeft (4);
    youtubeBtn.setBounds (row2.removeFromLeft (66));
    row2.removeFromLeft (4);
    tidalBtn.setBounds (row2.removeFromLeft (50));
    row2.removeFromLeft (4);
    amazonBtn.setBounds (row2.removeFromLeft (62));
    row2.removeFromLeft (4);
    soundcloudBtn.setBounds (row2.removeFromLeft (82));
}

void TopBarComponent::paint (juce::Graphics& g)
{
    RareLookAndFeel::drawPanelFrame (g, getLocalBounds().toFloat(), tokens, currentEval.active);

    auto area = getLocalBounds().reduced (10, 6);
    auto row1 = area.removeFromTop (24);

    // Embedded 06 Arcade Hand vector mark
    {
        const float ox = static_cast<float> (row1.getX() + 2);
        const float oy = static_cast<float> (row1.getY() + 2);
        const float s = 1.65f;
        auto px = [&] (int gx, int gy, int gw, int gh, juce::Colour c) {
            g.setColour (c);
            g.fillRect (ox + gx * s, oy + gy * s, gw * s, gh * s);
        };
        px (2, 1, 2, 5, tokens.textPrimary);
        px (8, 1, 2, 5, tokens.textPrimary);
        px (4, 4, 4, 2, tokens.textPrimary);
        px (1, 5, 2, 3, tokens.textPrimary);
        px (2, 6, 8, 4, tokens.textPrimary);
        px (3, 10, 6, 2, tokens.accentPrimary);
        row1.removeFromLeft (24);
    }

    // RM-01 Cyan catalog badge
    auto catBadge = row1.removeFromLeft (44).reduced (0, 2);
    g.setColour (tokens.accentPrimary);
    g.fillRoundedRectangle (catBadge.toFloat(), 4.0f);
    g.setColour (juce::Colour (0xFF080808));
    g.setFont (tokens.makeFont (10.5f, true));
    g.drawText ("RM-01", catBadge, juce::Justification::centred);
    row1.removeFromLeft (6);

    // Brand mark
    g.setColour (tokens.textPrimary);
    g.setFont (tokens.makeFont (15.0f, true));
    g.drawText ("RARE METER", row1.removeFromLeft (104), juce::Justification::centredLeft);

    // Version pill
    auto verPill = row1.removeFromLeft (48).reduced (0, 3);
    g.setColour (tokens.bgMeterWell);
    g.fillRoundedRectangle (verPill.toFloat(), 4.0f);
    g.setColour (tokens.textMuted);
    g.setFont (tokens.makeFont (9.5f, true));
    g.drawText ("v" + juce::String (JucePlugin_VersionString), verPill, juce::Justification::centred);

    area.removeFromTop (6);
    auto row2 = area.removeFromTop (24);
    row2.removeFromLeft (560); // after platform buttons

    if (row2.getWidth() > 40)
    {
        if (currentEval.active)
        {
            auto badge = row2.removeFromLeft (70).reduced (0, 2);
            g.setColour (tokens.accentPreview);
            if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (badge.toFloat(), 4.0f);
            else g.fillRect (badge);
            g.setColour (tokens.bgCanvas);
            g.setFont (tokens.makeFont (tokens.captionSize, true));
            g.drawText ("PREVIEW", badge, juce::Justification::centred);
            row2.removeFromLeft (8);
        }

        g.setColour (currentEval.active ? tokens.accentPreview : tokens.textSecondary);
        g.setFont (tokens.makeFont (tokens.bodySize, currentEval.active));
        g.drawFittedText (juce::String (currentEval.summaryText), row2, juce::Justification::centredLeft, 1);
    }
}

} // namespace rare::ui
