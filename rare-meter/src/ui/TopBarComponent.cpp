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

    themeBtn.onClick = [this]
    {
        currentTheme = (currentTheme == ThemeId::Modern) ? ThemeId::EightBit : ThemeId::Modern;
        setThemeState (currentTheme, crtGlow, currentPalette, retroSfx);
        if (onThemeChanged)
            onThemeChanged (currentTheme, crtGlow, currentPalette, retroSfx);
    };
    addAndMakeVisible (themeBtn);

    paletteBox.addItem ("Arcade", 1);
    paletteBox.addItem ("GameBoy", 2);
    paletteBox.addItem ("Famicom", 3);
    paletteBox.addItem ("AmberVFD", 4);
    paletteBox.setSelectedId (1, juce::dontSendNotification);
    paletteBox.onChange = [this]
    {
        currentPalette = static_cast<EightBitPalette> (std::clamp (paletteBox.getSelectedId() - 1, 0, 3));
        if (onThemeChanged)
            onThemeChanged (currentTheme, crtGlow, currentPalette, retroSfx);
    };
    addAndMakeVisible (paletteBox);

    crtBtn.setClickingTogglesState (true);
    crtBtn.setToggleState (true, juce::dontSendNotification);
    crtBtn.onClick = [this]
    {
        crtGlow = crtBtn.getToggleState();
        if (onThemeChanged)
            onThemeChanged (currentTheme, crtGlow, currentPalette, retroSfx);
    };
    addAndMakeVisible (crtBtn);

    sfxBtn.setClickingTogglesState (true);
    sfxBtn.setToggleState (true, juce::dontSendNotification);
    sfxBtn.onClick = [this]
    {
        retroSfx = sfxBtn.getToggleState();
        if (onThemeChanged)
            onThemeChanged (currentTheme, crtGlow, currentPalette, retroSfx);
    };
    addAndMakeVisible (sfxBtn);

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
    setThemeState (ThemeId::Modern, true, EightBitPalette::ArcadeCrt, true);
}

void TopBarComponent::setTokens (const DesignTokens& newTokens)
{
    tokens = newTokens;
    for (auto* btn : { &spotifyBtn, &appleBtn, &youtubeBtn, &tidalBtn, &amazonBtn, &soundcloudBtn })
        btn->setColour (juce::TextButton::buttonOnColourId, tokens.accentPreview);
    offBtn.setColour (juce::TextButton::buttonOnColourId, tokens.meterSafe);
    themeBtn.setColour (juce::TextButton::buttonOnColourId, tokens.accentPrimary);
    crtBtn.setColour (juce::TextButton::buttonOnColourId, tokens.accentReference);
    sfxBtn.setColour (juce::TextButton::buttonOnColourId, tokens.accentSecondary);
    repaint();
}

void TopBarComponent::setLayoutPreset (LayoutPreset preset)
{
    currentLayout = preset;
    for (int i = 0; i < 5; ++i)
        layoutBtns[static_cast<size_t> (i)].setToggleState (i == static_cast<int> (preset), juce::dontSendNotification);
}

void TopBarComponent::setThemeState (ThemeId theme, bool crtEnabled, EightBitPalette palette, bool sfxEnabled)
{
    currentTheme = theme;
    crtGlow = crtEnabled;
    currentPalette = palette;
    retroSfx = sfxEnabled;

    const bool is8Bit = (theme == ThemeId::EightBit);
    themeBtn.setButtonText (is8Bit ? "8-BIT" : "MODERN");
    themeBtn.setToggleState (is8Bit, juce::dontSendNotification);

    paletteBox.setVisible (is8Bit);
    paletteBox.setSelectedId (static_cast<int> (palette) + 1, juce::dontSendNotification);
    crtBtn.setVisible (is8Bit);
    crtBtn.setToggleState (crtEnabled, juce::dontSendNotification);
    crtBtn.setButtonText (palette == EightBitPalette::GameBoy ? "LCD" : "CRT");
    sfxBtn.setVisible (is8Bit);
    sfxBtn.setToggleState (sfxEnabled, juce::dontSendNotification);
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

    // Row 1: Brand (left) | Layout Presets (center) | Theme + [Palette, CRT, SFX] (right)
    auto row1 = area.removeFromTop (26);
    row1.removeFromLeft (236);

    if (sfxBtn.isVisible())
    {
        sfxBtn.setBounds (row1.removeFromRight (44));
        row1.removeFromRight (4);
    }
    if (crtBtn.isVisible())
    {
        crtBtn.setBounds (row1.removeFromRight (44));
        row1.removeFromRight (4);
    }
    if (paletteBox.isVisible())
    {
        paletteBox.setBounds (row1.removeFromRight (94));
        row1.removeFromRight (4);
    }
    themeBtn.setBounds (row1.removeFromRight (82));
    row1.removeFromRight (10);

    const int presetW = std::min (74, std::max (56, (row1.getWidth() - 16) / 5));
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
    offBtn.setBounds (row2.removeFromLeft (38));
    row2.removeFromLeft (4);
    spotifyBtn.setBounds (row2.removeFromLeft (62));
    row2.removeFromLeft (3);
    spotifyModeBox.setBounds (row2.removeFromLeft (90));
    row2.removeFromLeft (4);
    appleBtn.setBounds (row2.removeFromLeft (84));
    row2.removeFromLeft (4);
    youtubeBtn.setBounds (row2.removeFromLeft (66));
    row2.removeFromLeft (4);
    tidalBtn.setBounds (row2.removeFromLeft (48));
    row2.removeFromLeft (4);
    amazonBtn.setBounds (row2.removeFromLeft (62));
    row2.removeFromLeft (4);
    soundcloudBtn.setBounds (row2.removeFromLeft (84));
}

void TopBarComponent::paint (juce::Graphics& g)
{
    RareLookAndFeel::drawPanelFrame (g, getLocalBounds().toFloat(), tokens, currentEval.active, tokens.accentPreview);

    auto area = getLocalBounds().reduced (10, 6);
    auto row1 = area.removeFromTop (26);

    // Custom Rare Meter 3-bar iconic VU emblem
    auto logoBox = row1.removeFromLeft (22).reduced (0, 4).toFloat();
    const float bw = (logoBox.getWidth() - 4.0f) / 3.0f;
    const float heights[3] = { 0.55f, 1.0f, 0.75f };
    const juce::Colour cols[3] = { tokens.meterSafe, tokens.accentPrimary, tokens.accentReference };
    for (int i = 0; i < 3; ++i)
    {
        const float h = logoBox.getHeight() * heights[i];
        auto bar = juce::Rectangle<float> (logoBox.getX() + static_cast<float> (i) * (bw + 2.0f),
                                           logoBox.getBottom() - h, bw, h);
        if (tokens.crtGlow)
        {
            g.setColour (cols[i].withAlpha (0.28f));
            g.fillRect (bar.expanded (1.5f));
        }
        g.setColour (cols[i]);
        g.fillRect (bar);
    }
    row1.removeFromLeft (8);

    // Brand wordmark
    auto brandArea = row1.removeFromLeft (142);
    if (tokens.crtGlow)
    {
        g.setColour (tokens.accentPrimary.withAlpha (0.25f));
        g.setFont (tokens.makeBrandFont (17.5f));
        g.drawText ("RARE METER", brandArea.translated (0, 1), juce::Justification::centredLeft);
    }
    g.setColour (tokens.textPrimary);
    g.setFont (tokens.makeBrandFont (17.5f));
    g.drawText ("RARE METER", brandArea, juce::Justification::centredLeft);

    // Subtle "8 BIT ENG" badge pill
    auto tagBox = row1.removeFromLeft (64).reduced (0, 5).toFloat();
    g.setColour (tokens.accentPrimary.withAlpha (0.14f));
    if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (tagBox, 4.0f);
    else g.fillRect (tagBox);
    g.setColour (tokens.accentPrimary.withAlpha (0.6f));
    g.drawRect (tagBox, 1.0f);
    g.setFont (tokens.makeFont (8.5f, true));
    g.drawText ("8 BIT ENG", tagBox.toNearestInt(), juce::Justification::centred);

    // Subtle divider line between Row 1 and Row 2
    g.setColour (tokens.border.withAlpha (0.55f));
    g.drawHorizontalLine (row1.getBottom() + 3, static_cast<float> (area.getX()), static_cast<float> (area.getRight()));

    area.removeFromTop (6);
    auto row2 = area.removeFromTop (24);
    row2.removeFromLeft (578);

    if (row2.getWidth() > 40)
    {
        if (currentEval.active)
        {
            auto badge = row2.removeFromLeft (72).reduced (0, 2).toFloat();
            if (tokens.crtGlow)
            {
                g.setColour (tokens.accentPreview.withAlpha (0.28f));
                g.fillRect (badge.expanded (2.0f));
            }
            g.setColour (tokens.accentPreview);
            if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (badge, 4.0f);
            else g.fillRect (badge);
            g.setColour (tokens.bgCanvas);
            g.setFont (tokens.makeFont (tokens.captionSize, true));
            g.drawText ("PREVIEW", badge.toNearestInt(), juce::Justification::centred);
            row2.removeFromLeft (6);

            auto gainChip = row2.removeFromLeft (60).reduced (0, 2).toFloat();
            g.setColour (tokens.accentPreview.withAlpha (0.16f));
            if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (gainChip, 4.0f);
            else g.fillRect (gainChip);
            g.setColour (tokens.accentPreview);
            g.drawRect (gainChip, 1.0f);
            g.setFont (tokens.makeNumericFont (tokens.captionSize, true));
            const double displayGain = (std::abs (currentEval.appliedGainDb) < 0.05) ? 0.0 : currentEval.appliedGainDb;
            const juce::String gainStr = (displayGain > 0.05 ? "+" : "")
                                       + juce::String (displayGain, 1) + " dB";
            g.drawText (gainStr, gainChip.toNearestInt(), juce::Justification::centred);
            row2.removeFromLeft (8);
        }

        g.setColour (currentEval.active ? tokens.textPrimary : tokens.textSecondary);
        g.setFont (tokens.makeFont (tokens.bodySize, currentEval.active));
        g.drawFittedText (juce::String (currentEval.summaryText), row2, juce::Justification::centredLeft, 1);
    }
}

} // namespace rare::ui
