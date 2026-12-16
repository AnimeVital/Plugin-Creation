# Rare Vinyl — Product Spec (v0.1)

Rare Music / 8 Bit Engineering. Owner: Roman (Romanchikku). Spec author: RareTune Dev.
Goal: instant lo-fi record texture—crackle, hiss, turntable rumble, and gentle wow & flutter—in one clean, zero-headache plugin, in two live-switchable looks: **8-bit** and **Modern**.
Tier: **Free** (lead-magnet giveaway). Difficulty: **S**.

## 1. Formats, IDs, and platforms
- Formats: VST3, AU, CLAP, Standalone. Windows 10+ (x64) and macOS 12+ (universal: `arm64` + `x86_64`).
- Must load cleanly in FL Studio, Ableton Live, Logic Pro, Reaper, Bitwig, Studio One.
- Plugin IDs: Manufacturer `Rrmc`, Plugin Code `Rvnl`, Bundle/CLAP ID `com.raremusic.rarevinyl`, AU type `aufx`.
- Stereo and mono inputs. Sample rates 44.1k–192k. Any buffer size, including variable sizes.
- Zero latency when Wow & Flutter are at 0%. When Wow & Flutter are active, keep delay center minimal (~10–15 ms) or report latency consistently so parallel buses stay aligned.

## 2. Controls
- **Crackle**: Amount (0–100%), Density (few pops to constant), Tone (dull to sharp).
- **Hiss**: Amount (0–100%), Tone (dark to bright).
- **Rumble**: Amount (0–100%) — low turntable mechanical rumble.
- **Pitch Modulation**: Wow (slow pitch drift, 0–100%), Flutter (fast pitch jitter, 0–100%).
- **Age** (0–100% macro): sweeps Crackle, Hiss, and Rumble together from "new record" to "worn thrift-store copy" (acts as a scalable macro offset without locking individual knobs).
- **Noise Stereo Width** (0–100%): mono-centered to wide stereo vinyl surface noise.
- **Mix** (0–100%): scales total effect intensity (noise level + pitch modulation depth) cleanly without dry/wet comb filtering against the modulated delay.
- **Output** (-24 dB to +12 dB).
- **Noise Only** (toggle): mutes dry input and bypasses wow/flutter, soloing pure vinyl noise at 100% for layering on a separate track.
- **New Vinyl** (button): regenerates the PRNG seed so two instances on different tracks never share identical crackle timing; the active 64-bit seed is saved with the DAW project.
- **DAW Automation & Right-Click Menu**: Every continuous/toggle control is an automatable APVTS parameter with `beginChangeGesture()`/`endChangeGesture()` and right-click wired to `getHostContext()->getContextMenuForParameter(param)` (enabling native *"Create automation clip"* / *"Show automation"* in FL Studio and VST3/CLAP hosts, with a Reset-to-Default fallback).

## 3. DSP approach
- **Deterministic Seeded PRNG**: Use a fast, real-time-safe PRNG (`Xoroshiro128+` or `PCG32`) initialized from the stored seed. Reset PRNG phase deterministically on `prepareToPlay` / offline bounce start so renders are repeatable, while free-running naturally during continuous live playback.
- **Crackle**: Poisson impulse process where Density controls event rate (λ). Each impulse triggers a short decaying filtered burst (variable decay + bandpass/highpass controlled by Tone), plus rare larger scratch transients.
- **Hiss**: Band-shaped white/pink noise approximating vinyl surface noise, shaped by a tilt/low-pass filter controlled by Hiss Tone.
- **Rumble**: Low-passed noise (< 80 Hz) combined with subtle periodic platter-rotation components around 33⅓ RPM (~0.555 Hz) and its low harmonics, high-pass guarded at ~18 Hz to avoid DC/subsonic waste.
- **Wow & Flutter**: Shared modulated fractional delay line (`rare_dsp::ModulatedDelay`, cubic/Lagrange interpolation) driven by a slow wow LFO (~0.4–1.2 Hz + smoothed random drift) and fast flutter LFO (~6–12 Hz). Designed to be reused directly by **Rare Tape** and **Rare Wobble**.
- **Noise Width**: Independent L/R noise generators blended via Mid/Side width matrix.
- **Pass-through**: When Mix = 0% (or all generators + Wow/Flutter = 0% and Output = 0 dB), audio passes bit-identically.

## 4. Presets and state
- Built-in factory presets: **Clean Spin**, **Dusty Crate**, **Thrift Store**, **Rainy Night**, **Warped Record**.
- Full DAW state save/restore (all parameters, active theme, and 64-bit vinyl seed).

## 5. Looks (Two-theme system)
- Brand tokens: Background `#080808`, Cream `#EADFC2`, Yellow `#F5C518`, Purple `#7B3FC4`, Ink `#15110E`.
- Fonts: `Press Start 2P` (8-bit) and `IBM Plex Mono` (Modern), embedded via `juce_add_binary_data`.
- Same layout across both themes, live-switchable, resizable with HiDPI / Retina support (default ~760×440).
- **8-bit theme**: Pixel turntable viewed from above; platter spins while audio plays (or transport runs); crackle bursts appear as pixel dust specks on the platter; chunky pixel knobs and buttons.
- **Modern theme**: Dark panel with a thin cream record-groove ring in the center (subtle animated rotation + crackle micro-ticks), yellow and purple arc knobs, `IBM Plex Mono` labels.

## 6. Quality bar (non-negotiable)
- Zero audio-thread allocations, locks, file I/O, or logging.
- CPU: < 1% of one core at 48 kHz / 256 samples with UI closed; UI renders smoothly at 30–60 fps.
- Passes `pluginval` strictness 10 on Windows and macOS for all formats (`auval` on macOS).
- Catch2 unit tests:
  - Bit-identical pass-through when all effects are zeroed / Mix = 0%.
  - Deterministic render: same seed + same input produces bit-identical output across runs; `New Vinyl` produces a different noise sequence.
  - Crackle impulse rate scales monotonically with Density; Noise Only mutes dry input; Rumble energy stays below 120 Hz with no DC offset.
  - Wow & Flutter pitch modulation produces expected frequency deviation without zipper noise or NaN/Inf across 44.1k–192k.

## 7. Content proof & later
- Proof content: before/after on a clean beat ("clean loop to dusty crate"), "make a beat sound like a record" short, ear comparison against popular vinyl plugins.
- Later (not v1): 45/78 RPM platter speed selector, warp-sync to host tempo, custom dust-pattern export.
