#include "TimelineComponent.h"
#include "RareLookAndFeel.h"
#include "themes/ModernTheme.h"
#include <algorithm>
#include <cmath>

namespace rare::ui
{

TimelineComponent::TimelineComponent()
{
    tokens = makeModernTheme();
    mixBuckets.resize (static_cast<size_t> (300.0 * kBucketsPerSec));

    overlayToggle.setClickingTogglesState (true);
    overlayToggle.setToggleState (true, juce::dontSendNotification);
    overlayToggle.onClick = [this] { showLoudnessOverlay = overlayToggle.getToggleState(); repaint(); };
    addAndMakeVisible (overlayToggle);

    zoomInBtn.onClick = [this]
    {
        zoomWindowSec = std::clamp (zoomWindowSec * 0.65, 15.0, 600.0);
        repaint();
    };
    zoomOutBtn.onClick = [this]
    {
        zoomWindowSec = std::clamp (zoomWindowSec * 1.5, 15.0, 600.0);
        repaint();
    };
    addAndMakeVisible (zoomInBtn);
    addAndMakeVisible (zoomOutBtn);
}

void TimelineComponent::setTokens (const DesignTokens& newTokens)
{
    tokens = newTokens;
    repaint();
}

void TimelineComponent::setReferenceData (std::shared_ptr<const rare::dsp::ReferenceTrackData> data,
                                          double offsetSec,
                                          double mixDropSec,
                                          double refDropSec)
{
    refData = std::move (data);
    refOffsetSec = offsetSec;
    mixDropMarkerSec = mixDropSec;
    refDropMarkerSec = refDropSec;
}

void TimelineComponent::setPlayhead (double dawTimeSec, bool isPlaying, double intLufs, bool hasInt)
{
    playheadSec = std::max (0.0, dawTimeSec);
    playing = isPlaying;
    integratedLufs = intLufs;
    hasIntegrated = hasInt;

    if (autoFollow)
    {
        if (playheadSec > scrollStartSec + zoomWindowSec * 0.85)
            scrollStartSec = std::max (0.0, playheadSec - zoomWindowSec * 0.25);
        else if (playheadSec < scrollStartSec)
            scrollStartSec = std::max (0.0, playheadSec - zoomWindowSec * 0.1);
    }
}

void TimelineComponent::ingestMixSample (double dawTimeSec, float minPeak, float maxPeak, double momentaryLufs, double shortTermLufs)
{
    if (dawTimeSec < 0.0 || dawTimeSec > 1800.0)
        return;

    const auto idx = static_cast<size_t> (std::floor (dawTimeSec * kBucketsPerSec));
    if (idx >= mixBuckets.size())
        mixBuckets.resize (std::min<size_t> (idx + 600, static_cast<size_t> (1800.0 * kBucketsPerSec)));

    if (idx < mixBuckets.size())
    {
        auto& b = mixBuckets[idx];
        if (! b.populated)
        {
            b.minPeak = minPeak;
            b.maxPeak = maxPeak;
            b.populated = true;
        }
        else
        {
            b.minPeak = std::min (b.minPeak, minPeak);
            b.maxPeak = std::max (b.maxPeak, maxPeak);
        }
        b.momentaryLufs = static_cast<float> (momentaryLufs);
        b.shortTermLufs = static_cast<float> (shortTermLufs);
    }
}

void TimelineComponent::clearMixHistory()
{
    for (auto& b : mixBuckets)
        b = {};
    scrollStartSec = 0.0;
    repaint();
}

juce::Rectangle<float> TimelineComponent::getMixLaneBounds() const
{
    auto r = getLocalBounds().toFloat().reduced (10.0f, 6.0f);
    r.removeFromTop (34.0f); // header (20) + clean time ruler strip (14)
    const float laneH = (r.getHeight() - 5.0f) * 0.5f;
    return r.withHeight (laneH);
}

juce::Rectangle<float> TimelineComponent::getRefLaneBounds() const
{
    auto r = getLocalBounds().toFloat().reduced (10.0f, 6.0f);
    r.removeFromTop (34.0f);
    const float laneH = (r.getHeight() - 5.0f) * 0.5f;
    return r.withTop (r.getY() + laneH + 5.0f).withHeight (laneH);
}

double TimelineComponent::getVisibleDurationSec() const noexcept
{
    return zoomWindowSec;
}

double TimelineComponent::getViewStartSec() const noexcept
{
    return scrollStartSec;
}

void TimelineComponent::resized()
{
    auto header = getLocalBounds().reduced (10, 4).removeFromTop (19);
    zoomOutBtn.setBounds (header.removeFromRight (22));
    header.removeFromRight (3);
    zoomInBtn.setBounds (header.removeFromRight (22));
    header.removeFromRight (6);
    overlayToggle.setBounds (header.removeFromRight (96));
}

void TimelineComponent::paint (juce::Graphics& g)
{
    RareLookAndFeel::drawPanelFrame (g, getLocalBounds().toFloat(), tokens);

    auto header = getLocalBounds().reduced (10, 4).removeFromTop (19);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.sectionTitleSize, true));
    const int mins = static_cast<int> (playheadSec) / 60;
    const double secs = playheadSec - static_cast<double> (mins * 60);

    juce::String title = "TIMELINE  |  " + juce::String (mins) + ":" + juce::String (secs, 1).paddedLeft ('0', 4);
    if (refData != nullptr)
        title += "  |  REF OFFSET " + juce::String (refOffsetSec >= 0.0 ? "+" : "") + juce::String (refOffsetSec, 2) + "s";
    g.drawText (title, header.withTrimmedRight (156), juce::Justification::centredLeft);

    const auto mixRect = getMixLaneBounds();
    const auto refRect = getRefLaneBounds();
    const double viewStart = getViewStartSec();
    const double viewDur = getVisibleDurationSec();

    auto timeToX = [&] (double t, const juce::Rectangle<float>& lane) -> float
    {
        return lane.getX() + static_cast<float> ((t - viewStart) / viewDur) * lane.getWidth();
    };

    // Dedicated crisp Time Ruler strip above the lanes (zero overlap with waveforms!)
    auto rulerRect = juce::Rectangle<float> (mixRect.getX(), mixRect.getY() - 14.0f, mixRect.getWidth(), 13.0f);
    const double tickStep = (viewDur <= 45.0) ? 5.0 : ((viewDur <= 180.0) ? 15.0 : 30.0);
    const double firstTick = std::ceil (viewStart / tickStep) * tickStep;
    g.setFont (tokens.makeNumericFont (9.0f, false));
    for (double t = firstTick; t <= viewStart + viewDur; t += tickStep)
    {
        const float x = timeToX (t, mixRect);
        g.setColour (tokens.textMuted);
        const int m = static_cast<int> (t) / 60;
        const int s = static_cast<int> (t) % 60;
        g.drawText (juce::String (m) + ":" + juce::String (s).paddedLeft ('0', 2),
                    static_cast<int> (x) + 2, static_cast<int> (rulerRect.getY()), 34, 12,
                    juce::Justification::centredLeft);
        g.setColour (tokens.border.withAlpha (0.7f));
        g.drawVerticalLine (static_cast<int> (x), rulerRect.getY() + 2.0f, rulerRect.getBottom());
    }

    auto drawLaneWell = [&] (const juce::Rectangle<float>& lane, const juce::String& tag, juce::Colour accent)
    {
        RareLookAndFeel::drawInstrumentWell (g, lane, tokens);

        // Subtle center axis + time gridlines
        g.setColour (tokens.gridLine.withAlpha (0.7f));
        g.drawHorizontalLine (static_cast<int> (lane.getCentreY()), lane.getX() + 1.0f, lane.getRight() - 1.0f);
        for (double t = firstTick; t <= viewStart + viewDur; t += tickStep)
        {
            const float x = timeToX (t, lane);
            g.setColour (tokens.gridLine.withAlpha (0.45f));
            g.drawVerticalLine (static_cast<int> (x), lane.getY() + 1.0f, lane.getBottom() - 1.0f);
        }

        // Crisp translucent lane tag pill on top-right
        g.setFont (tokens.makeFont (9.0f, true));
        const int tw = static_cast<int> (std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), tag))) + 12;
        auto pill = juce::Rectangle<float> (lane.getRight() - static_cast<float> (tw) - 4.0f, lane.getY() + 3.0f,
                                            static_cast<float> (tw), 13.0f);
        g.setColour (tokens.bgCanvas.withAlpha (0.82f));
        if (tokens.cornerRadius > 0.5f) g.fillRoundedRectangle (pill, 3.0f);
        else g.fillRect (pill);
        g.setColour (accent.withAlpha (0.85f));
        g.drawRect (pill, 1.0f);
        g.drawText (tag, pill.toNearestInt(), juce::Justification::centred);
    };

    // 1. Mix Lane
    drawLaneWell (mixRect, "MIX (A)", tokens.accentPrimary);

    const float mixMidY = mixRect.getCentreY();
    const float mixHalfH = mixRect.getHeight() * 0.44f;
    const int pixelW = std::max (1, static_cast<int> (mixRect.getWidth()));
    const int stepPx = tokens.steppedCurves ? 4 : 2;

    for (int px = 0; px < pixelW; px += stepPx)
    {
        const double t0 = viewStart + (static_cast<double> (px) / static_cast<double> (pixelW)) * viewDur;
        const auto bIdx = static_cast<size_t> (std::max (0.0, std::floor (t0 * kBucketsPerSec)));
        if (bIdx < mixBuckets.size() && mixBuckets[bIdx].populated)
        {
            const float yTop = mixMidY - std::clamp (mixBuckets[bIdx].maxPeak, 0.0f, 1.0f) * mixHalfH;
            const float yBot = mixMidY - std::clamp (mixBuckets[bIdx].minPeak, -1.0f, 0.0f) * mixHalfH;
            const float colW = static_cast<float> (std::max (1, stepPx - (tokens.steppedCurves ? 1 : 0)));
            const float x = mixRect.getX() + static_cast<float> (px);
            g.setColour (tokens.accentPrimary.withAlpha (0.35f));
            g.fillRect (x, yTop, colW, std::max (2.0f, yBot - yTop));
            // Bright inner energy core
            const float coreTop = mixMidY - (mixMidY - yTop) * 0.55f;
            const float coreBot = mixMidY + (yBot - mixMidY) * 0.55f;
            g.setColour (tokens.accentPrimary.withAlpha (0.85f));
            g.fillRect (x, coreTop, colW, std::max (1.5f, coreBot - coreTop));
        }
    }

    // Loudness overlay on Mix lane
    if (showLoudnessOverlay)
    {
        auto lufsToY = [&] (double lufs, const juce::Rectangle<float>& lane) -> float
        {
            const double norm = std::clamp ((lufs + 48.0) / 48.0, 0.0, 1.0);
            return lane.getBottom() - static_cast<float> (norm) * lane.getHeight();
        };

        juce::Path shortTermPath;
        bool started = false;
        for (int px = 0; px < pixelW; px += std::max (2, stepPx))
        {
            const double t = viewStart + (static_cast<double> (px) / static_cast<double> (pixelW)) * viewDur;
            const auto bIdx = static_cast<size_t> (std::max (0.0, std::floor (t * kBucketsPerSec)));
            if (bIdx < mixBuckets.size() && mixBuckets[bIdx].populated && mixBuckets[bIdx].shortTermLufs > -65.0f)
            {
                const float x = mixRect.getX() + static_cast<float> (px);
                const float y = lufsToY (mixBuckets[bIdx].shortTermLufs, mixRect);
                if (! started) { shortTermPath.startNewSubPath (x, y); started = true; }
                else shortTermPath.lineTo (x, y);
            }
            else
            {
                started = false;
            }
        }
        g.setColour (tokens.accentSecondary);
        g.strokePath (shortTermPath, juce::PathStrokeType (1.6f));

        if (hasIntegrated && integratedLufs > -65.0)
        {
            const float intY = lufsToY (integratedLufs, mixRect);
            g.setColour (tokens.meterTarget.withAlpha (0.75f));
            g.drawHorizontalLine (static_cast<int> (intY), mixRect.getX() + 1.0f, mixRect.getRight() - 1.0f);
        }
    }

    auto drawDropFlag = [&] (float x, const juce::Rectangle<float>& lane, const juce::String& label)
    {
        g.setColour (tokens.accentPreview);
        g.drawVerticalLine (static_cast<int> (x), lane.getY() + 1.0f, lane.getBottom() - 1.0f);
        auto flag = juce::Rectangle<float> (x, lane.getY() + 2.0f, 52.0f, 12.0f);
        g.fillRect (flag);
        g.setColour (tokens.bgCanvas);
        g.setFont (tokens.makeFont (8.5f, true));
        g.drawText (label, flag.toNearestInt(), juce::Justification::centred);
    };

    if (mixDropMarkerSec >= viewStart && mixDropMarkerSec <= viewStart + viewDur)
        drawDropFlag (timeToX (mixDropMarkerSec, mixRect), mixRect, "MIX DROP");

    // 2. Reference Lane
    const juce::String refTag = (refData != nullptr)
        ? ("REF (B): " + juce::String (refData->displayName))
        : "REF (B): DROP AUDIO FILE";
    drawLaneWell (refRect, refTag, tokens.accentReference);

    if (refData != nullptr && ! refData->waveform.empty())
    {
        const float refMidY = refRect.getCentreY();
        const float refHalfH = refRect.getHeight() * 0.44f;

        for (int px = 0; px < pixelW; px += stepPx)
        {
            const double dawT = viewStart + (static_cast<double> (px) / static_cast<double> (pixelW)) * viewDur;
            const double refT = dawT + refOffsetSec;
            if (refT < 0.0 || refT > refData->durationSec)
                continue;

            const auto bIdx = static_cast<size_t> (std::clamp (
                static_cast<int> (std::floor (refT * rare::dsp::ReferenceTrackData::kWaveformBucketsPerSec)),
                0,
                static_cast<int> (refData->waveform.size()) - 1));
            const auto& pk = refData->waveform[bIdx];
            const float yTop = refMidY - std::clamp (pk.maxVal, 0.0f, 1.0f) * refHalfH;
            const float yBot = refMidY - std::clamp (pk.minVal, -1.0f, 0.0f) * refHalfH;
            const float colW = static_cast<float> (std::max (1, stepPx - (tokens.steppedCurves ? 1 : 0)));
            const float x = refRect.getX() + static_cast<float> (px);
            g.setColour (tokens.accentReference.withAlpha (0.35f));
            g.fillRect (x, yTop, colW, std::max (2.0f, yBot - yTop));
            const float coreTop = refMidY - (refMidY - yTop) * 0.55f;
            const float coreBot = refMidY + (yBot - refMidY) * 0.55f;
            g.setColour (tokens.accentReference.withAlpha (0.85f));
            g.fillRect (x, coreTop, colW, std::max (1.5f, coreBot - coreTop));
        }

        if (showLoudnessOverlay && ! refData->frames.empty())
        {
            juce::Path refLufsPath;
            bool started = false;
            for (int px = 0; px < pixelW; px += std::max (3, stepPx))
            {
                const double dawT = viewStart + (static_cast<double> (px) / static_cast<double> (pixelW)) * viewDur;
                const double refT = dawT + refOffsetSec;
                if (refT < 0.0 || refT > refData->durationSec) { started = false; continue; }

                if (const auto* fr = refData->getFrameAtTime (refT); fr != nullptr && fr->shortTermLufs > -65.0)
                {
                    const double norm = std::clamp ((fr->shortTermLufs + 48.0) / 48.0, 0.0, 1.0);
                    const float x = refRect.getX() + static_cast<float> (px);
                    const float y = refRect.getBottom() - static_cast<float> (norm) * refRect.getHeight();
                    if (! started) { refLufsPath.startNewSubPath (x, y); started = true; }
                    else refLufsPath.lineTo (x, y);
                }
            }
            g.setColour (tokens.accentReference.brighter (0.4f));
            g.strokePath (refLufsPath, juce::PathStrokeType (1.4f));
        }

        if (refDropMarkerSec >= 0.0)
        {
            const double markerDawT = refDropMarkerSec - refOffsetSec;
            if (markerDawT >= viewStart && markerDawT <= viewStart + viewDur)
                drawDropFlag (timeToX (markerDawT, refRect), refRect, "REF DROP");
        }
    }

    // 3. Glowing Playhead needle with top diamond/triangle cap across both lanes
    if (playheadSec >= viewStart && playheadSec <= viewStart + viewDur)
    {
        const float px = timeToX (playheadSec, mixRect);
        if (tokens.crtGlow)
        {
            g.setColour (tokens.textPrimary.withAlpha (0.22f));
            g.fillRect (px - 3.0f, mixRect.getY(), 6.0f, refRect.getBottom() - mixRect.getY());
        }
        g.setColour (playing ? tokens.textPrimary : tokens.textSecondary);
        g.fillRect (px - 1.0f, mixRect.getY() - 2.0f, 2.0f, refRect.getBottom() - mixRect.getY() + 2.0f);

        juce::Path cap;
        cap.addTriangle (px - 5.0f, rulerRect.getBottom() - 6.0f,
                         px + 5.0f, rulerRect.getBottom() - 6.0f,
                         px, rulerRect.getBottom() + 1.0f);
        g.fillPath (cap);
    }
}

void TimelineComponent::mouseDown (const juce::MouseEvent& e)
{
    const auto refRect = getRefLaneBounds();
    if (refData != nullptr && refRect.contains (e.position))
    {
        draggingRefOffset = true;
        dragStartX = e.position.x;
        dragInitialOffsetSec = refOffsetSec;
    }
}

void TimelineComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingRefOffset || refData == nullptr)
        return;

    const auto refRect = getRefLaneBounds();
    const double dx = static_cast<double> (e.position.x - dragStartX);
    const double deltaSec = -(dx / std::max (1.0, static_cast<double> (refRect.getWidth()))) * zoomWindowSec;
    refOffsetSec = std::clamp (dragInitialOffsetSec + deltaSec, -600.0, 600.0);

    if (onOffsetChanged)
        onOffsetChanged (refOffsetSec);
    repaint();
}

void TimelineComponent::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isShiftDown())
    {
        autoFollow = false;
        scrollStartSec = std::max (0.0, scrollStartSec - wheel.deltaY * zoomWindowSec * 0.15);
    }
    else
    {
        const double factor = (wheel.deltaY > 0.0f) ? 0.85 : 1.18;
        zoomWindowSec = std::clamp (zoomWindowSec * factor, 15.0, 600.0);
    }
    repaint();
}

} // namespace rare::ui
