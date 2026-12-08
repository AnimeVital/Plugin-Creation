# Rare Meter

**Rare Music / 8 Bit Engineering** — an all-in-one mix & master metering plugin (VST3, AU, CLAP, Standalone) with broadcast-exact ITU-R BS.1770-4 / EBU R128 loudness metering, stereo field & mono-compatibility diagnostics, FFT spectrum & spectrogram analysis, streaming platform loudness preview, and playhead-synced Reference A/B comparison — in two live-switchable looks: **Modern** and **8-Bit**.

## Features
- **Loudness & Dynamics (ITU-R BS.1770-4 / EBU R128):** Exact K-weighting (44.1k–192k), Momentary (400 ms), Short-Term (3 s), Gated Integrated (-70 LUFS abs / -10 LU rel), LRA (EBU Tech 3342), 4x oversampled True Peak (dBTP), Sample Peak, PLR, PSR, zoomable history graph, and DAW song-start Auto-Reset.
- **Stereo & Spectrum:** Goniometer (Lissajous) & Polar stereo field, Phase Correlation (-1..+1) + history strip, L/R Balance, 4-band LR4 Stereo Width with `< 120 Hz` Mono Warning, selectable FFT (`2K`–`16K`), `1/3` & `1/6` octave smoothing, slope tilt (`0` / `3` / `4.5 dB/oct`), Peak Hold, Average, `L+R / Mid / Side / L / R`, and Spectrogram.
- **Platform Preview (`resources/platforms.json`):** Audible loudness preview for **Spotify (Normal / Loud / Quiet), Apple Music, YouTube, Tidal, Amazon Music, SoundCloud** with plain-English gain readouts and an unmistakable **PREVIEW** badge. Bit-identical pass-through when Off.
- **Playhead-Synced Reference A/B (4 Slots):** Drag-and-drop WAV, AIFF, FLAC, MP3, OGG; background offline analysis; click-free 15 ms crossfade (`B` / `Tab` shortcut + automatable/MIDI-learnable host parameter); Integrated / Live Short-Term Level Match; Offset nudge & **Align Drop** workflow.
- **Timeline & Side-by-Side Comparison:** Stacked Mix + Reference waveform timeline with loudness overlay, Overlay / Split / Difference spectrum modes, plain-English tonal diagnostics, and Snapshot freeze.
- **Two Themes Built on One Token System:** **Modern** (dark flat studio) and **8-Bit** (chunky LED meters, stepped curves, optional CRT scanlines/glow), resizable (min `900x560`) with HiDPI support and 5 layout presets (`Full`, `Loudness`, `Stereo`, `Spectrum`, `Reference`).

## Build from Source (C++20 / CMake / JUCE 8)

```bash
# Configure (fetches JUCE 8, clap-juce-extensions, and Catch2 automatically)
cmake -S rare-meter -B build -DCMAKE_BUILD_TYPE=Release

# Build VST3, CLAP, Standalone (and AU on macOS) + unit tests
cmake --build build --config Release --parallel

# Run Catch2 test suite (includes EBU Tech 3341 / 3342 & <2% CPU benchmark)
ctest --test-dir build -C Release --output-on-failure
```

## Updating Streaming Platform Targets
All streaming platform targets, up/down normalization rules, and True Peak ceilings live in [`resources/platforms.json`](resources/platforms.json) — no C++ changes required.
