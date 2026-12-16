# Rare EQ — Product Spec (v0.1)

Rare Music / 8 Bit Engineering. Owner: Roman (Romanchikku). Spec author: RareTune Dev.
Goal: a clean, musical, zero-latency parametric EQ with a live pre/post spectrum and bands you grab and drag right on the curve—with an **original Rare face** in two live-switchable looks: **8-bit** and **Modern**.
Tier: **Paid candidate** (optional 8-band Free SKU). Difficulty: **L**.

## 1. Design & legal guardrail (mandatory)
- **Original UI only**: Do **not** copy FabFilter Pro-Q's panel layout, glowing circular band-dot styling, floating bottom control strip, color scheme, or typography.
- **No third-party marks**: Never use FabFilter, Pro-Q, or competitor names/logos in the UI, presets, identifiers, or screenshots.
- **Clean-room DSP**: Implement from published filter design literature (Robert Bristow-Johnson's *Audio EQ Cookbook*, Zavalishin's *Art of VA Filter Design* TPT-SVF, and Martin Vicanek's *Matched One-Pole Digital Shelving Filters* / *Matched Second-Order Digital Filters*)—no copied or GPL plugin code.

## 2. Formats, IDs, and platforms
- Formats: VST3, AU, CLAP, Standalone. Windows 10+ (x64) and macOS 12+ (universal: `arm64` + `x86_64`).
- Must load cleanly in FL Studio, Ableton Live, Logic Pro, Reaper, Bitwig, Studio One.
- Plugin IDs: Manufacturer `Rrmc`, Plugin Code `Reqq`, Bundle/CLAP ID `com.raremusic.rareeq`, AU type `aufx`.
- Stereo and mono inputs. Sample rates 44.1k–192k. Any buffer size, including variable sizes.
- **Zero latency** (Minimum Phase in v1). Bit-identical pass-through when all bands are inactive or at 0 dB gain (with Output = 0 dB).

## 3. Controls & workflow
- **Up to 24 bands** (pre-allocated in DSP; optional `RARE_EQ_FREE_8BAND` compile flag caps at 8 bands).
- **Direct manipulation on the curve**:
  - Double-click anywhere on the EQ canvas to create a band at that frequency and gain.
  - Drag a node to set Frequency (10 Hz–30 kHz, log scale) and Gain (-30 dB to +30 dB).
  - Mouse wheel (or Shift-drag / Q handle) adjusts Q (`0.1` to `30.0`).
  - Right-click or inspector menu selects band type, slope, and placement.
- **Band types**: `Bell`, `Low Shelf`, `High Shelf`, `Low Cut`, `High Cut` (slopes `6`, `12`, `18`, `24`, `36`, `48`, `72`, `96 dB/oct`), `Notch`, `Band-Pass`, `Tilt Shelf`.
- **Per-band stereo placement**: `Stereo`, `Left`, `Right`, `Mid`, `Side`.
- **Live Spectrum**: Pre-EQ and Post-EQ FFT curves behind the EQ response (reusing `rare-meter`'s `SpectrumAnalyzer` with dual lock-free taps), configurable tilt (`0` / `3` / `4.5 dB/oct`), freeze, and **Spectrum Grab** (hover/pause over a resonant peak to inspect its frequency and click-drag to create a cut/boost band right on it).
- **Band Solo**: Auditions the selected band's frequency range via a clean bandpass solo filter with automatic level-safety compensation so narrow-Q sweeps never blast monitors.
- **Workflow tools**: Global `A/B` state compare, `Undo / Redo` stack, Output Gain (-24 dB to +24 dB), Scale (0–200% macro scaling of all bell/shelf gains), Global Bypass, Auto-Gain option.
- **DAW Automation & Right-Click Menu**: All 24 bands' parameters (Active, Frequency, Gain, Q, Type, Slope, Placement, Solo) plus global Output/Scale/Bypass are automatable APVTS parameters with `beginChangeGesture()`/`endChangeGesture()`, and right-clicking any inspector control or band node exposes JUCE 8's `getHostContext()->getContextMenuForParameter(param)` alongside band type/placement options so users can create DAW automation clips directly.

## 4. DSP approach
- **Double-precision filter state & coefficients** (`double` internal arithmetic) so low-frequency cuts/bells (10–60 Hz) at 96k/192k remain numerically rock-solid with no coefficient quantization noise.
- **Filter topologies**:
  - RBJ Audio EQ Cookbook biquads (or TPT-SVF for glitch-free fast modulation) with cascaded Butterworth sections for steep `6–96 dB/oct` Low/High Cuts.
  - Optional **Vicanek matched-response bells/shelves** near Nyquist so high-frequency boosts/cuts don't cramp unnaturally at 44.1/48 kHz without needing oversampling.
- **Click-Free Editing**: Per-sample parameter smoothing on frequency, gain, and Q; short crossfade (~5–10 ms) when adding, removing, bypassing, or changing band type/routing so edits never click.
- **M/S & L/R Routing**: Encode Stereo → Mid/Side only when at least one Mid or Side band is active, avoiding unnecessary matrix math on pure stereo instances.
- **Magnitude Response Computation**: Exact analytical complex transfer function $H(e^{j\omega})$ evaluation per band for the UI curve (instant, artifact-free, matches audio to < 0.05 dB).

## 5. Presets and state
- Built-in presets: **Vocal Air & Cleanup**, **808 Low-End Sculpt**, **Master Tilt & Polish**, **Lo-Fi Radio Band**, **Harshness Notch**, **Side-Only High Shine**.
- Full DAW state save/restore (all 24 bands, A/B slot, spectrum settings, and theme).

## 6. Looks (Original Rare face — Two-theme system)
- Brand tokens: `#080808`, `#EADFC2`, `#F5C518`, `#7B3FC4`, `#15110E`; fonts `Press Start 2P` (8-bit) and `IBM Plex Mono` (Modern).
- Same layout across both themes, live-switchable, resizable (min ~920×540) with HiDPI / Retina support.
- **Modern theme**: Dark `#080808` canvas, crisp cream combined EQ curve with soft purple under-curve fill, **yellow diamond band nodes** (distinct from circular competitor dots), and a **slim dedicated inspector rail on the right** showing selected band Frequency, Gain, Q, Type, Slope, Placement, and Solo (distinct placement from Pro-Q's bottom strip), `IBM Plex Mono` readouts.
- **8-bit theme**: EQ curve rendered as a stepped pixel line over a chunky pixel-block spectrum; band nodes are distinct small **pixel sprites per band type** (bell, shelf, cut, notch, tilt); a crisp pixel readout header/inspector box shows the selected band's exact values.

## 7. Quality bar (non-negotiable)
- Zero audio-thread allocations, locks, file I/O, or logging (all 24 bands pre-allocated in `prepareToPlay`).
- CPU: < 2% of one core at 48 kHz / 256 samples with 8 active bands and UI closed; UI draws at 30–60 fps.
- Passes `pluginval` strictness 10 on Windows and macOS (`auval` on macOS).
- Catch2 unit tests:
  - Analytical vs measured frequency response agrees within ±0.1 dB across all band types (Bell, Shelf, Cut 6–96 dB/oct, Notch, Band-Pass, Tilt) from 20 Hz to 18 kHz at 44.1k, 48k, 96k, and 192k.
  - Vicanek Nyquist matching shows < 0.5 dB cramping at 16 kHz / 44.1 kHz.
  - Low-frequency stability: 20 Hz high-Q bell and 96 dB/oct cut at 192 kHz remain stable with zero NaN/Inf or blow-up.
  - Click-free band add/remove, type switch, and M/S switch (bounded sample-to-sample derivative).
  - Bit-identical pass-through when no bands are active.

## 8. Content proof & later
- Proof content: mix cleanup session video, "find the harsh frequency" with Band Solo, vocal before/after.
- Later (v2, out of scope for v1): Dynamic EQ per band, Linear Phase mode, Piano-roll frequency ruler, Match EQ.
