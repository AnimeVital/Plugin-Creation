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
    mixBuckets.resize (static_cast<size_t> (300.0 * kBucketsPerSec)); // pre-allocate 5 min, grows up to 30 min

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
    auto r = getLocalBounds().toFloat().reduced (8.0f, 6.0f);
    r.removeFromTop (20.0f); // header bar
    const float laneH = (r.getHeight() - 6.0f) * 0.5f;
    return r.withHeight (laneH);
}

juce::Rectangle<float> TimelineComponent::getRefLaneBounds() const
{
    auto r = getLocalBounds().toFloat().reduced (8.0f, 6.0f);
    r.removeFromTop (20.0f);
    const float laneH = (r.getHeight() - 6.0f) * 0.5f;
    return r.withTop (r.getY() + laneH + 6.0f).withHeight (laneH);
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
    auto header = getLocalBounds().reduced (8, 4).removeFromTop (18);
    zoomOutBtn.setBounds (header.removeFromRight (22));
    header.removeFromRight (3);
    zoomInBtn.setBounds (header.removeFromRight (22));
    header.removeFromRight (6);
    overlayToggle.setBounds (header.removeFromRight (92));
}

void TimelineComponent::paint (juce::Graphics& g)
{
    RareLookAndFeel::drawPanelFrame (g, getLocalBounds().toFloat(), tokens);

    auto header = getLocalBounds().reduced (10, 4).removeFromTop (18);
    g.setColour (tokens.textSecondary);
    g.setFont (tokens.makeFont (tokens.sectionTitleSize, true));
    const int mins = static_cast<int> (playheadSec) / 60;
    const double secs = playheadSec - static_cast<double> (mins * 60);
    juce::String title = "TIMELINE  |  PLAYHEAD " + juce::String (mins) + ":" + juce::String (secs, 1).paddedLeft ('0', 4);
    if (refData != nullptr)
        title += "  |  REF OFFSET " + juce::String (refOffsetSec >= 0.0 ? "+" : "") + juce::String (refOffsetSec, 2) + "s (drag ref lane to nudge)";
    g.drawText (title, header.withTrimmedRight (150), juce::Justification::centredLeft);

    const auto mixRect = getMixLaneBounds();
    const auto refRect = getRefLaneBounds();
    const double viewStart = getViewStartSec();
    const double viewDur = getVisibleDurationSec();

    auto timeToX = [&] (double t, const juce::Rectangle<float>& lane) -> float
    {
        return lane.getX() + static_cast<float> ((t - viewStart) / viewDur) * lane.getWidth();
    };

    auto drawLaneBg = [&] (const juce::Rectangle<float>& lane, const juce::String& label, juce::Colour accent)
    {
        g.setColour (tokens.bgMeterWell);
        if (tokens.cornerRadius > 0.5f)
            g.fillRoundedRectangle (lane, 4.0f);
        else
            g.fillRect (lane);

        g.setColour (tokens.gridLine);
        g.drawHorizontalLine (static_cast<int> (lane.getCentreY()), lane.getX(), lane.getRight());

        // Time ticks every 10s or 30s depending on zoom
        const double tickStep = (viewDur <= 60.0) ? 5.0 : ((viewDur <= 180.0) ? 15.0 : 30.0);
        const double firstTick = std::ceil (viewStart / tickStep) * tickStep;
        g.setFont (tokens.makeNumericFont (9.5f, false));
        for (double t = firstTick; t <= viewStart + viewDur; t += tickStep)
        {
            const float x = timeToX (t, lane);
            g.setColour (tokens.gridLine.withAlpha (0.7f));
            g.drawVerticalLine (static_cast<int> (x), lane.getY(), lane.getBottom());
            g.setColour (tokens.textMuted);
            const int m = static_cast<int> (t) / 60;
            const int s = static_cast<int> (t) % 60;
            g.drawText (juce::String (m) + ":" + juce::String (s).paddedLeft ('0', 2),
                        static_cast<int> (x) + 3, static_cast<int> (lane.getY()) + 1, 36, 12,
                        juce::Justification::centredLeft);
        }

        g.setColour (accent.withAlpha (0.85f));
        g.setFont (tokens.makeFont (tokens.captionSize, true));
        g.drawText (label, lane.toNearestInt().reduced (6, 2), juce::Justification::bottomLeft);
    };

    // 1. Mix Lane
    drawLaneBg (mixRect, "YOUR MIX (fills in on playback)", tokens.accentPrimary);

    const float mixMidY = mixRect.getCentreY();
    const float mixHalfH = mixRect.getHeight() * 0.44f;
    const int pixelW = std::max (1, static_cast<int> (mixRect.getWidth()));
    const int stepPx = tokens.steppedCurves ? 3 : 1;

    g.setColour (tokens.accentPrimary.withAlpha (0.48f));
    for (int px = 0; px < pixelW; px += stepPx)
    {
        const double t0 = viewStart + (static_cast<double> (px) / static_cast<double> (pixelW)) * viewDur;
        const auto bIdx = static_cast<size_t> (std::max (0.0, std::floor (t0 * kBucketsPerSec)));
        if (bIdx < mixBuckets.size() && mixBuckets[bIdx].populated)
        {
            const float yTop = mixMidY - std::clamp (mixBuckets[bIdx].maxPeak, 0.0f, 1.0f) * mixHalfH;
            const float yBot = mixMidY - std::clamp (mixBuckets[bIdx].minPeak, -1.0f, 0.0f) * mixHalfH;
            g.fillRect (mixRect.getX() + static_cast<float> (px), yTop,
                        static_cast<float> (stepPx), std::max (1.5f, yBot - yTop));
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
            g.setColour (tokens.meterTarget.withAlpha (0.85f));
            g.drawHorizontalLine (static_cast<int> (intY), mixRect.getX(), mixRect.getRight());
        }
    }

    // Mix drop marker
    if (mixDropMarkerSec >= viewStart && mixDropMarkerSec <= viewStart + viewDur)
    {
        const float mx = timeToX (mixDropMarkerSec, mixRect);
        g.setColour (tokens.accentPreview);
        g.drawVerticalLine (static_cast<int> (mx), mixRect.getY(), mixRect.getBottom());
        g.drawText ("DROP", static_cast<int> (mx) + 2, static_cast<int> (mixRect.getY()) + 12, 34, 12, juce::Justification::centredLeft);
    }

    // 2. Reference Lane
    const juce::String refLabel = (refData != nullptr)
        ? ("REFERENCE: " + juce::String (refData->displayName) + "  (click/drag to shift offset)")
        : "REFERENCE SLOT EMPTY — drag & drop WAV / AIFF / FLAC / MP3 anywhere";
    drawLaneBg (refRect, refLabel, tokens.accentReference);

    if (refData != nullptr && ! refData->waveform.empty())
    {
        const float refMidY = refRect.getCentreY();
        const float refHalfH = refRect.getHeight() * 0.44f;

        g.setColour (tokens.accentReference.withAlpha (0.50f));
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
            g.fillRect (refRect.getX() + static_cast<float> (px), yTop,
                        static_cast<float> (stepPx), std::max (1.5f, yBot - yTop));
        }

        // Reference loudness overlay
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
            g.setColour (tokens.accentReference.brighter (0.35f));
            g.strokePath (refLufsPath, juce::PathStrokeType (1.4f));
        }

        // Reference drop marker (in DAW timeline coordinates = refDropMarkerSec - refOffsetSec)
        if (refDropMarkerSec >= 0.0)
        {
            const double markerDawT = refDropMarkerSec - refOffsetSec;
            if (markerDawT >= viewStart && markerDawT <= viewStart + viewDur)
            {
                const float rx = timeToX (markerDawT, refRect);
                g.setColour (tokens.accentPreview);
                g.drawVerticalLine (static_cast<int> (rx), refRect.getY(), refRect.getBottom());
                g.drawText ("REF DROP", static_cast<int> (rx) + 2, static_cast<int> (refRect.getY()) + 12, 54, 12, juce::Justification::centredLeft);
            }
        }
    }

    // 3. Shared Playhead across both lanes
    if (playheadSec >= viewStart && playheadSec <= viewStart + viewDur)
    {
        const float px = timeToX (playheadSec, mixRect);
        g.setColour (playing ? tokens.textPrimary : tokens.textSecondary);
        g.fillRect (px - 1.0f, mixRect.getY(), 2.0f, refRect.getBottom() - mixRect.getY());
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
    // Dragging waveform right means moving audio later -> decreasing offset (refT = dawT + offset)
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
