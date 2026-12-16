# Rare Wobble — Product Spec (v0.1)

Rare Music / 8 Bit Engineering. Owner: Roman (Romanchikku). Spec author: RareTune Dev.
Goal: instant tape-like pitch drift or seasick wobble for keys, Rhodes, samples, and full beats—with stereo drift spread and organic randomness—in two live-switchable looks: **8-bit** and **Modern**.
Tier: **Free** (lightweight standalone built on `rare_dsp::ModulatedDelay`, or optionally shipped as presets inside Rare Vinyl / Rare Tape). Difficulty: **S–M**.

## 1. Formats, IDs, and platforms
- Formats: VST3, AU, CLAP, Standalone. Windows 10+ (x64) and macOS 12+ (universal: `arm64` + `x86_64`).
- Must load cleanly in FL Studio, Ableton Live, Logic Pro, Reaper, Bitwig, Studio One.
- Plugin IDs: Manufacturer `Rrmc`, Plugin Code `Rwbl`, Bundle/CLAP ID `com.raremusic.rarewobble`, AU type `aufx`.
- Stereo and mono inputs. Sample rates 44.1k–192k. Any buffer size, including variable sizes.
- Minimal delay center (~10–15 ms) reported cleanly via `setLatencySamples()` (or zero-latency pass-through when Mix = 0% / Depth = 0%).

## 2. Controls
- **Drift** (0–100%): ultra-slow, organic tape pitch wander (~0.08–0.35 Hz smoothed random walk).
- **Wow** (0–100%): classic cyclical tape/record pitch swell (~0.4–2.0 Hz).
- **Flutter** (0–100%): fast pitch shimmer/jitter (~6–14 Hz).
- **Wobble Rate** (`0.1 Hz`–`8.0 Hz`, optional host-tempo sync toggle): scales the primary wobble speed.
- **Depth** (0–100%): master pitch-excursion multiplier (subtle ±5 cents up to seasick ±100+ cents).
- **Randomness** (0–100%): blends deterministic sine LFOs toward smoothed stochastic drift so the wobble never sounds robotic or repetitive.
- **Stereo Spread** (0–100%): decorrelates L and R delay modulation (0% = mono-linked pitch drift; 100% = lush independent stereo drift).
- **Mix** (0–100%): 100% = pure pitch vibrato/drift; lower values blend dry + modulated for chorus/detune texture.
- **Output** (-24 dB to +12 dB).
- **DAW Automation & Right-Click Menu**: Every control is an automatable APVTS parameter with `beginChangeGesture()`/`endChangeGesture()` and right-click wired to `getHostContext()->getContextMenuForParameter(param)` (enabling native *"Create automation clip"* / *"Show automation"* in FL Studio and VST3/CLAP hosts, with a Reset-to-Default fallback).

## 3. DSP approach
- **Shared Delay Engine**: Reuses `rare_dsp::ModulatedDelay` (built for Rare Vinyl & Rare Tape) with 4-point cubic/Hermite fractional delay interpolation for artifact-free pitch shifting across 44.1k–192k.
- **Modulation Sources**:
  - Slow Drift: deterministic seeded PRNG (`Xoroshiro128+`) passed through a 2nd-order low-pass smoother (0.1–0.4 Hz) for natural non-repeating pitch wander.
  - Wow & Flutter: phase-continuous sine/triangle LFOs modulated by Randomness (rate + amplitude jitter).
  - Stereo Spread: independent phase-offset LFOs and decorrelated L/R random-walk generators blended smoothly from linked (0%) to independent (100%).
- **Deterministic Renders**: Seed saved in DAW state and reset cleanly on `prepareToPlay` / offline bounce start so renders are repeatable.
- **Pass-Through**: Bit-identical pass-through when Mix = 0% (or Depth = 0% and Output = 0 dB).

## 4. Presets and state
- Built-in presets: **Warm Rhodes Drift**, **Dusty Tape Keys**, **Seasick Lo-Fi**, **Wide Stereo Detune**, **Flutter Shimmer**, **Broken Walkman**.
- Full DAW state save/restore (all parameters, seed, and theme).

## 5. Looks (Two-theme system)
- Brand tokens: `#080808`, `#EADFC2`, `#F5C518`, `#7B3FC4`, `#15110E`; fonts `Press Start 2P` (8-bit) and `IBM Plex Mono` (Modern).
- Same layout across both themes, live-switchable, resizable with HiDPI support (default ~680×400).
- **8-bit theme**: Live pixel waveform that visibly bends and warps horizontally/vertically in real time with pitch deviation; chunky pixel knobs.
- **Modern theme**: Smooth cream pitch-drift trace (plus subtle purple R-channel ghost trace as Stereo Spread increases) scrolling across a `#080808` panel, yellow accent controls, `IBM Plex Mono` labels.

## 6. Quality bar (non-negotiable)
- Zero audio-thread allocations, locks, file I/O, or logging.
- CPU: < 1% of one core at 48 kHz / 256 samples, UI closed.
- Passes `pluginval` strictness 10 on Windows and macOS (`auval` on macOS).
- Catch2 unit tests:
  - Bit-identical pass-through when Depth = 0% or Mix = 0%.
  - Measured pitch excursion scales monotonically with Depth and matches target cent range without clicks, zipper noise, or NaN/Inf.
  - Stereo Spread = 0% keeps identical L/R output on mono input; Stereo Spread > 0% produces measurable L/R decorrelation.
  - Deterministic render: identical seed + input yields identical output across runs.

## 7. Content proof & later
- Proof content: Rhodes / keys loop before/after "tape drift" short.
- Decision note: If the crew prefers fewer separate plugins, Rare Wobble's presets and Stereo Spread can alternatively be folded into Rare Vinyl or Rare Tape.
