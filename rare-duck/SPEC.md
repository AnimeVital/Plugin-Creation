# Rare Duck — Product Spec (v0.1)

Rare Music / 8 Bit Engineering. Owner: Roman (Romanchikku). Spec author: RareTune Dev.
Goal: clean, click-free tempo-synced pumping and ducking without sidechain routing headaches—plus optional external sidechain and internal low-end trigger—with a drawable pump curve in two live-switchable looks: **8-bit** and **Modern**.
Tier: **Free**. Difficulty: **M**.

## 1. Formats, IDs, and platforms
- Formats: VST3, AU, CLAP, Standalone. Windows 10+ (x64) and macOS 12+ (universal: `arm64` + `x86_64`).
- Must load cleanly in FL Studio, Ableton Live, Logic Pro, Reaper, Bitwig, Studio One.
- Plugin IDs: Manufacturer `Rrmc`, Plugin Code `Rdck`, Bundle/CLAP ID `com.raremusic.rareduck`, AU type `aufx`.
- Bus layout: Main Stereo (or Mono) In/Out + **optional Stereo Sidechain Input bus** (`BusesProperties().withInput("Sidechain", stereo, false)`). Must pass `pluginval` both with and without the sidechain bus enabled.
- Sample rates 44.1k–192k. Any buffer size, including variable sizes.
- Zero latency when Lookahead = 0 ms; reports exact delay via `setLatencySamples()` when Lookahead > 0 ms.

## 2. Controls
- **Mode**:
  - **Sync**: locks directly to the host beat grid (no sidechain routing needed).
  - **Sidechain**: triggers from the external sidechain bus.
  - **Detect**: triggers internally from a low-passed copy of the main input (so kicks/808s trigger ducking automatically).
- **Drawable Pump Curve Editor**:
  - Editable breakpoints with adjustable tension/curve handles (or smooth Bezier segments).
  - Curve presets: **Classic Pump**, **Soft Duck**, **Gate Chop**, **Tight Kick**, **Offbeat Swell**.
- **Length** (Sync mode): `1/16`, `1/8`, `1/4`, `1/2`, `1 bar`, `2 bars` (plus dotted/triplet options).
- **Depth** (0–100%): scales how deep the ducking curve attenuates (up to -∞ dB / full mute at 100%).
- **Smoothing / De-Click** (0–15 ms): slews sharp curve edges to prevent clicks on sub-bass.
- **Sidechain / Detect Controls**:
  - **Trigger Filter**: Bandpass / Low-pass frequency (e.g., 30 Hz–500 Hz in Detect mode; HP/LP in Sidechain mode) with Audition toggle.
  - **Threshold** (-60 dB to 0 dB), **Attack** (0.1–50 ms), **Release** (10–1000 ms).
  - **Lookahead** (0–10 ms): delays main audio path cleanly so transients are ducked before they hit.
- **Mix** (0–100%) and **Output** (-24 dB to +12 dB).
- **DAW Automation & Right-Click Menu**: Every control (Mode, Length, Depth, Smoothing, Trigger Filter, Threshold, Attack, Release, Lookahead, Mix, Output) is an automatable APVTS parameter with `beginChangeGesture()`/`endChangeGesture()` and right-click wired to `getHostContext()->getContextMenuForParameter(param)` (enabling native *"Create automation clip"* / *"Show automation"* in FL Studio and VST3/CLAP hosts, with a Reset-to-Default fallback).

## 3. DSP approach
- **Sync Engine**: Reads host `AudioPlayHead` PPQ position and BPM per block, advancing phase sample-accurately across the block. Handles mid-bar transport starts, DAW loop jumps, and tempo changes smoothly without glitches. Falls back to internal clock when host transport is stopped (optional preview).
- **Envelope Follower (Sidechain / Detect)**: Peak/RMS hybrid detector fed by a 2nd-order SVF trigger filter; maps envelope excess above Threshold to gain reduction (or triggers one-shot curve playback in Sidechain-triggered curve mode).
- **Click-Free Gain Application**: Sample-accurate gain smoothing (one-pole or linear ramp) on all gain transitions, mode switches, and curve edits — zero zipper noise.
- **Lookahead Delay**: Pre-allocated fixed-max (10 ms at 192 kHz) ring buffer; dry path in Mix is delay-matched to Lookahead so parallel blending stays phase-aligned.
- **UI Telemetry**: Lock-free ring buffer streams live playhead phase, input waveform preview, and applied gain-reduction curve to the UI.

## 4. Presets and state
- Built-in presets: **Classic 1/4 Pump**, **Lo-Fi Pad Breathe**, **Sidechain Vocal Duck**, **Kick Detect Glue**, **1/8 Gate Chop**, **Subtle Groove**.
- Full DAW state save/restore (all parameters, custom curve breakpoints + tensions, and theme).

## 5. Looks (Two-theme system)
- Brand tokens: `#080808`, `#EADFC2`, `#F5C518`, `#7B3FC4`, `#15110E`; fonts `Press Start 2P` (8-bit) and `IBM Plex Mono` (Modern).
- Same layout across both themes, live-switchable, resizable with HiDPI support (default ~800×460).
- **8-bit theme**: Pump curve drawn as chunky pixel blocks over a stepped waveform shadow; a pixel kick icon flashes on each beat/trigger.
- **Modern theme**: Smooth cream gain curve on `#080808` background, subtle purple beat-grid lines, yellow draggable breakpoint dots and live playhead cursor.

## 6. Quality bar (non-negotiable)
- Zero audio-thread allocations, locks, file I/O, or logging (curve edits swap lock-free double-buffered lookup tables).
- CPU: < 1% of one core at 48 kHz / 256 samples, UI closed.
- Passes `pluginval` strictness 10 on Windows and macOS (including sidechain bus tests) and `auval` on macOS.
- Catch2 unit tests:
  - Sync accuracy: phase aligns to PPQ across mid-bar starts, loop wraps, and varying buffer sizes (32, 64, 128, 256, 513 samples).
  - Click-free switching: switching modes or editing curve mid-sine produces bounded sample-to-sample derivative (no clicks).
  - Sidechain & Detect triggering: low-frequency burst triggers expected gain reduction while high-frequency content above Trigger Filter does not.
  - Lookahead latency matches `getLatencySamples()` and aligns Mix dry/wet cleanly.
  - Curve breakpoints serialize and deserialize identically in DAW state.

## 7. Content proof & later
- Proof content: lo-fi pad pump before/after, beat groove comparison with and without ducking.
- Later (not v1): multiband ducking (duck lows only), MIDI-note trigger mode.
