# Rare Meter — Manual Test Plan & Crew Blind-Test Checklist

Every milestone includes automated Catch2 + `pluginval --strictness-level 10` checks AND the DAW / human verification steps below.

## 1. Formats, Host Loading & Pass-Through
- [ ] Install VST3, CLAP, Standalone (Windows 10+ x64 & macOS 12+ universal) and AU (macOS) from CI artifacts.
- [ ] Load Rare Meter last on the Master bus in:
  - [ ] FL Studio (VST3)
  - [ ] Ableton Live (VST3 / AU)
  - [ ] Logic Pro (AU)
  - [ ] Reaper (VST3 / CLAP)
  - [ ] Bitwig Studio (CLAP / VST3)
  - [ ] Studio One (VST3)
- [ ] Run a phase-inverted null test with Preview = Off and A/B = Mix (A); confirm output cancels bit-identically to `-inf dB` at 44.1 kHz, 48 kHz, 96 kHz, and 192 kHz on both mono and stereo buses.

## 2. Loudness Engine & Crew Blind Test (SPEC §§2 & 9)
- [ ] Feed a full song + EBU Tech 3341 / 3342 reference WAVs simultaneously into **Rare Meter**, **Youlean Loudness Meter**, **iZotope Insight**, and the DAW's built-in LUFS meter.
- [ ] Confirm Momentary, Short-Term, Integrated LUFS, LRA, and True Peak dBTP agree within **±0.1 LU / ±0.1 dBTP**.
- [ ] Verify **Reset** clears all loudness values, True Peak holds, and timeline history cleanly.
- [ ] Verify **Auto-Reset** triggers automatically when starting DAW transport from bar 1 / `0:00` (and stays off when toggled off).
- [ ] Verify Loudness-over-time graph zooms cleanly with mouse wheel and aligns to song playback.

## 3. Stereo Field & Spectrum Analyzer (SPEC §3)
- [ ] Test a mono track: Correlation reads `+1.00`, Goniometer draws a crisp vertical M line, 4-band width reads `0%`.
- [ ] Invert polarity on Right channel of a sub-bass (`< 120 Hz`): Correlation reads `-1.00` (red), **MONO WARNING (< 120 Hz)** banner illuminates immediately.
- [ ] Switch Goniometer <-> Polar Stereo Field view; confirm L/R balance tracks panning smoothly.
- [ ] Test Spectrum Analyzer controls live: FFT size (`2K`/`4K`/`8K`/`16K`), Smoothing (`No Sm`/`1/6`/`1/3 Oct`), Tilt (`0`/`3`/`4.5 dB/oct`), Channels (`L+R`/`Mid`/`Side`/`L`/`R`), Peak Hold, Average, and Spectrogram waterfall.

## 4. Streaming Platform Preview (SPEC §4)
- [ ] Play a hot master (`-10 LUFS`) and click **Spotify (Norm -14)**, **Spotify (Loud -11)**, **Spotify (Quiet -19)**, **Apple Music (-16)**, **YouTube (-14)**, **Tidal (-14)**, **Amazon (-14)**, **SoundCloud**.
- [ ] Confirm the amber **PREVIEW** badge appears, audible output level matches the displayed gain (e.g. `"Spotify will turn this down 4.0 dB"`), and the Integrated LUFS meter does NOT drift (meters pre-preview dry mix).
- [ ] Play a quiet acoustic mix (`-19 LUFS`): confirm YouTube / Tidal / Amazon stay at `0.0 dB` (down-only), while Spotify Normal and Apple Music turn it up respecting their True Peak ceilings.
- [ ] Click **Off** and verify immediate return to bit-identical pass-through.

## 5. Playhead-Synced Reference Track & A/B (SPEC §5)
- [ ] Drag & drop WAV, AIFF, FLAC, and MP3 files into Slots 1–4; verify background analysis completes with zero audio glitches.
- [ ] Start DAW playback at `0:32` and toggle **A / B** (UI button, `B` or `Tab` key, and DAW automation / MIDI CC): confirm click-free crossfade and exact playhead sync (`0:32 + offset`).
- [ ] Stop DAW transport while on **B (Reference)**: confirm output goes silent immediately.
- [ ] Toggle **Level Match** ON/OFF (and Integrated vs Live Short-Term mode): verify tone-only comparison when ON and raw LU difference readout when OFF.
- [ ] Test **Align Drop**: play to Mix hook -> click `Mark Mix Drop`; play/locate Ref hook -> click `Mark Ref Drop` -> click `Align Drops` -> confirm both hooks lock together in sync.

## 6. Timeline & Side-by-Side Comparison (SPEC §§6 & 7)
- [ ] Play through sections of your song and confirm the top **Your Mix** waveform fills in progressively across passes alongside the full **Reference** waveform.
- [ ] Drag the Reference waveform left/right in the Timeline and verify offset updates smoothly.
- [ ] Cycle Spectrum compare views: **Overlay**, **Split A|B**, and **Diff A-B**; confirm plain-English tonal insights (e.g. `"Mix is 2.5 dB lighter at 60-120 Hz"`) update live at the current playhead position.
- [ ] Confirm magenta Reference markers appear on each of the 4 Stereo Band Width bars.
- [ ] Click **Snapshot** to freeze both spectra for screenshots/content and click again to unfreeze.

## 7. Themes, Resizing, State Persistence & Performance (SPEC §§8 & 9)
- [ ] Switch live between **Modern** and **8-Bit** themes (and toggle **CRT** scanlines/glow in 8-Bit mode); confirm identical layout, sharp readability from 2 m away, and zero layout jump.
- [ ] Test all 5 layout presets: **Full**, **Loudness**, **Stereo**, **Spectrum**, **Reference**.
- [ ] Resize from `900x560` up to 4K HiDPI/Retina monitor; verify smooth 30–60 fps UI with no spikes.
- [ ] Save and reopen the DAW project; verify reference file paths, offsets, drop markers, active slot, A/B state, level match, platform preview, theme, layout preset, and spectrum settings all restore accurately.
- [ ] Close plugin UI and check DAW CPU meter at 48 kHz / 256 samples: verify `< 2%` of one core.
