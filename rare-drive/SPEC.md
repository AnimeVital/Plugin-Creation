# Rare Drive — Product Spec (v0.1)

Rare Music / 8 Bit Engineering. Owner: Roman (Romanchikku). Spec author: RareTune Dev.
Goal: a fast, punchy FET-style character compressor for drums, 808s, bass, and vocals—instant grab, punch, and harmonic attitude in a few focused controls—with an **original Rare face** in two live-switchable looks: **8-bit** and **Modern**.
Tier: **Paid candidate** (or free audience builder, TBD after crew content). Difficulty: **M–L**.

## 1. Design & legal guardrail (mandatory)
- **Original UI only**: Do **not** copy any 1176 / CLA-76 silver or blue faceplate, side-by-side oversized round Input/Output knob layout, vertical black ratio push-button column, or vintage VU needle placement.
- **No third-party marks**: Never use Universal Audio, Waves, "1176", "CLA-76", or similar names/logos in the UI, presets, identifiers, or screenshots.
- **Clean-room DSP**: Implement from published dynamic range compression literature (e.g., Giannoulis, Massberg & Reiss, *"Digital Dynamic Range Compressor Design — A Tutorial and Analysis"*, JAES 2012) and standard nonlinear modeling—no copied or GPL plugin code.

## 2. Formats, IDs, and platforms
- Formats: VST3, AU, CLAP, Standalone. Windows 10+ (x64) and macOS 12+ (universal: `arm64` + `x86_64`).
- Must load cleanly in FL Studio, Ableton Live, Logic Pro, Reaper, Bitwig, Studio One.
- Plugin IDs: Manufacturer `Rrmc`, Plugin Code `Rdrv`, Bundle/CLAP ID `com.raremusic.raredrive`, AU type `aufx`.
- Stereo (linked detector) and mono inputs. Sample rates 44.1k–192k. Any buffer size, including variable sizes.
- Oversampling latency reported accurately via `setLatencySamples()`.

## 3. Controls
- **Input** (-24 dB to +36 dB): drives the signal into the fixed-threshold FET compression stage.
- **Output** (-24 dB to +24 dB): makeup gain after compression and coloration.
- **Attack** (ultra-fast FET range: `20 µs` to `800 µs`, displayed clearly as fast → slow or µs readout).
- **Release** (`50 ms` to `1100 ms`, program-dependent dual-stage release).
- **Ratio**: `4`, `8`, `12`, `20`, and **`All`** (aggressive "all-buttons" character mode with heavy pumping, steeper/shifted knee, and extra harmonic grit).
- **Meter Mode**: `GR` (Gain Reduction), `IN` (Input), `OUT` (Output).
- **Mix** (0–100%): latency-compensated parallel compression (NY-style drum smash in one plugin).
- **Sidechain Filter** (Off / 20 Hz–300 Hz HPF): keeps sub-bass / 808s from over-pumping the detector.
- **Oversampling**: `2x` (default) / `4x` (HQ).
- **DAW Automation & Right-Click Menu**: Every control (Input, Output, Attack, Release, Ratio including `All`, Mix, Sidechain Filter) is an automatable APVTS parameter with `beginChangeGesture()`/`endChangeGesture()` and right-click wired to `getHostContext()->getContextMenuForParameter(param)` (enabling native *"Create automation clip"* / *"Show automation"* in FL Studio and VST3/CLAP hosts, with a Reset-to-Default fallback).

## 4. Sonic behavior & DSP approach
- **Topology**: Feedback compressor topology (classic FET feel) running inside a `2x` / `4x` oversampled block so sub-50 µs attack times are accurate without 1-sample-delay smearing and harmonic distortion stays alias-free. (Feed-forward option may be A/B tested during Milestone 2 before locking.)
- **Gain Computer**: Soft-knee curve whose knee width and threshold shift subtly with Ratio (`4` = smooth/musical, `20` = limiting, `All` = nonlinear aggressive knee + partial output trim compensation so toggling `All` doesn't blow out monitors).
- **Envelope**: Ultra-fast attack with **program-dependent release** (fast recovery on short drum transients, slower release on sustained vocals/notes to prevent distortion pumping).
- **FET Coloration**: Gentle asymmetric harmonic saturation (2nd + 3rd harmonics, DC-blocked) whose intensity scales dynamically with gain reduction and input drive (modeling FET drain-source nonlinearity + output transformer warmth).
- **Stereo Link**: Stereo peak/max detector link so stereo image never shifts on panned drums.
- **Dry/Wet Alignment**: Mix dry path is delay-matched to oversampling latency for phase-coherent parallel compression.

## 5. Presets and state
- Built-in presets: **Drum Bus Punch**, **Vocal In-Your-Face**, **808 Glue**, **Parallel Smash (All)**, **Bass Lock**, **Snare Snap**.
- Full DAW state save/restore (all parameters, meter mode, and theme).

## 6. Looks (Original Rare face — Two-theme system)
- Brand tokens: `#080808`, `#EADFC2`, `#F5C518`, `#7B3FC4`, `#15110E`; fonts `Press Start 2P` (8-bit) and `IBM Plex Mono` (Modern).
- Same layout across both themes, live-switchable, resizable with HiDPI support (default ~760×440).
- **8-bit theme**: Dark "arcade cabinet" panel. Input and Output as two vertical pixel sliders flanking the edges; Ratio as a horizontal row of pixel blocks that light yellow when active (`All` pulses/highlights); Gain Reduction as a segmented pixel bar that drains leftwards as it compresses, plus an optional 8-bit pixel needle toggle.
- **Modern theme**: Charcoal `#080808`/`#15110E` panel, cream vertical sliders at the left and right edges (Input / Output), a horizontal purple Gain Reduction meter across the center, Ratio as rounded tabs with yellow active accent, compact Attack/Release/Mix/SC-HPF strip below, `IBM Plex Mono` readouts.

## 7. Quality bar (non-negotiable)
- Zero audio-thread allocations, locks, file I/O, or logging.
- CPU: < 2.5% of one core at 48 kHz / 256 samples (`2x` oversampling), UI closed.
- Passes `pluginval` strictness 10 on Windows and macOS (`auval` on macOS).
- Catch2 unit tests:
  - Steady-state gain reduction curve verifies expected slope for `4`, `8`, `12`, `20`, and `All` ratios.
  - Attack/Release step-response test confirms sub-100 µs fast attack and program-dependent release difference between short impulse vs sustained tone.
  - Sidechain HPF prevents 40 Hz sine from triggering detector when set to 150 Hz.
  - Harmonic THD increases monotonically with Gain Reduction while staying alias-suppressed at 2x/4x and DC-free.
  - Parallel Mix at 50% has zero comb-filtering (latency-aligned dry path).
  - Crew blind test on drum bus, vocals, and parallel smash.

## 8. Content proof & later
- Proof content: drum bus punch before/after, vocal compression, parallel drum smash, crew blind test against their go-to FET compressor.
- Later (not v1): Dual-mono / M-S mode, external sidechain bus, selectable transformer color stage.
