# Rare Meter — Product Spec (v0.1)

Rare Music / 8 Bit Engineering. Owner: Roman (Romanchikku). Spec author: RareTune Dev.
Goal: a clean, trustworthy all-in-one mix/master meter (what Youlean Loudness Meter does, plus stereo,
spectrum and a playhead-synced reference A/B), in two switchable looks: **8-bit** and **Modern**.
Used by the Rare Music crew in sessions and content first; later given away / sold.

## 1. Formats and platforms
- VST3, AU, CLAP, plus a Standalone app. Windows 10+ (x64) and macOS 12+ (universal: arm64 + x86_64).
- Must load cleanly in FL Studio, Ableton Live, Logic Pro, Reaper, Bitwig, Studio One.
- AAX (Pro Tools) is out of scope for v1.
- Stereo and mono inputs. Sample rates 44.1k–192k. Any buffer size, including variable sizes.
- The plugin is pass-through by default (0 dB, bit-identical) except when previewing (section 4) or A/B (section 5).

## 2. Loudness (must match the standards, not "close enough")
Per ITU-R BS.1770-4 / EBU R128:
- K-weighting filter (exact coefficients, recalculated per sample rate).
- Momentary (400 ms), Short-term (3 s), Integrated (gated: -70 LUFS absolute, -10 LU relative).
- Loudness Range (LRA, EBU Tech 3342).
- True Peak (dBTP), at least 4x oversampling per BS.1770 Annex 2; sample peak too.
- PLR (peak to loudness ratio) and PSR (peak to short-term ratio) as dynamics readouts.
- Loudness-over-time graph (short-term and momentary lines, integrated line), scrollable/zoomable,
  aligned to the song's timeline (section 6).
- Reset button; auto-reset when the DAW transport starts from the song start (option).
- Validation: must pass the EBU Tech 3341 and 3342 test signal sets (put them in `tests/`).

## 3. Stereo and spectrum
- Correlation meter (-1 to +1), with a history strip.
- Goniometer / vectorscope (Lissajous) and a polar "stereo field" view.
- Stereo width per frequency band (low / low-mid / high-mid / high at least), plus a mono-compatibility warning
  when low end (< 120 Hz) goes wide or out of phase.
- Balance (L/R).
- Spectrum analyzer: FFT with selectable size, 1/3 and 1/6 octave smoothing, adjustable slope tilt (0, 3, 4.5 dB/oct),
  peak hold, average mode, and Mid / Side / L / R views.
- Optional spectrogram view.

## 4. Platform preview buttons
Buttons: **Spotify, Apple Music, YouTube, Tidal, Amazon Music, SoundCloud**, plus **Off**.
- Each one shows the gain that platform will apply, based on Integrated LUFS and True Peak, and lets you
  **hear** it (applies that gain to the output while the button is on, clearly marked "PREVIEW").
- Model each platform's real rules: target level, whether it turns quiet songs **up** or only turns loud songs down,
  and peak/limiter behavior (e.g. Spotify Normal vs Loud). Starting values to verify before shipping:
  Spotify Normal -14 LUFS (Loud -11, Quiet -19), Apple Music -16, YouTube -14 (down only), Tidal -14, Amazon -14.
  Keep these in one data table (`platforms.json`) so they can be updated without code changes.
- Show the result in plain words: "Spotify will turn this down 3.2 dB".

## 5. Reference track (the core feature)
- A reference slot: drag and drop an audio file (WAV, AIFF, FLAC in v1; MP3 if the library supports it on both OSes).
  Up to 4 reference slots (v1 can ship with 1, but design for several).
- The reference is analyzed fully in the background on load (integrated LUFS, LRA, true peak, waveform, spectrum over time).
- **Playhead sync:** the reference plays from the same position as the DAW. When the DAW is at 0:32 in your song,
  pressing B plays the reference from 0:32 (plus a user offset). Read position from the host transport
  (JUCE AudioPlayHead: time in seconds / PPQ, isPlaying). When the transport is stopped, the reference is silent.
- **Offset and alignment:** a nudge/offset control and a "align drop" mode: user sets one marker in their song and
  one in the reference (e.g. both hooks), and the two timelines lock to those markers.
- **A/B button** (and keyboard shortcut / MIDI-learnable): switches the plugin output between the DAW mix and the reference.
  Switching must be click-free (short crossfade, ~10–20 ms).
- **Level match:** on by default. Reference is gain-matched to the mix's loudness (integrated, or short-term live)
  so A/B compares tone, not volume. Toggle shows the raw difference ("Reference is 4.1 LU louder").
- Place the plugin on the **master**, last in the chain, so the A/B replaces the whole mix.

## 6. Timeline view (top of the window)
- Waveform overview of **your** song (built as the DAW plays; fills in over passes) and of the reference (full, from file),
  stacked, with a playhead showing where you are in both.
- Clicking the reference waveform moves its offset (it cannot move the DAW playhead; plugins can't reliably control transport).
- Loudness graph lines can be overlaid on the waveforms.

## 7. Side-by-side comparison
- Spectrum: mix and reference drawn together (overlay) or side by side, at the **same song position**.
- A **difference curve** (mix minus reference, smoothed) that says in plain words where you differ:
  "Mix is 2.5 dB lighter at 60–100 Hz", "3 dB more at 2–4 kHz".
- The same for stereo width per band and for loudness at that moment.
- A "snapshot" button to freeze both spectra at a point for screenshots and content.

## 8. Looks
- Two themes, switchable live, same layout: **8-bit** (pixel font, chunky meters, limited palette, CRT-style glow
  optional) and **Modern** (clean flat, anti-aliased, dark).
- Both built from one set of design tokens (colors, sizes, fonts) so neither feels like an afterthought.
- Resizable window (min ~900x560), with HiDPI / Retina support. Layout presets: Full, Loudness, Stereo, Spectrum, Reference.
- Every number readable at a glance from 2 m away: big integrated LUFS and true peak.

## 9. Quality bar (non-negotiable)
- No audio-thread allocations, locks, file I/O or logging. Analysis data goes to the UI through lock-free FIFOs.
- CPU: under 2% of one core at 48 kHz / 256 samples with the UI closed; the UI draws at 30–60 fps without spikes.
- Passes `pluginval` at strictness 10 on Windows and macOS for every format.
- Unit tests for every meter against known signals (sine at known level, EBU sets, pink noise, polarity-inverted stereo).
- Bit-identical pass-through test when preview and A/B are off.
- Saves and restores all state with the DAW project (including reference file path, offsets, theme).
- Crew blind test against Youlean, iZotope Insight and the DAW's own meters: numbers must agree within 0.1 LU.

## 10. Later (not v1)
- RareTune link: send a bounce or the reference to RareTune for the full analysis report.
- Key and BPM readout (reuse RareTune's detection) — groundwork for **Rare Key Link**.
- Export a loudness report (PNG / PDF) for content.
- AAX, licensing / activation, installer signing and notarization.
